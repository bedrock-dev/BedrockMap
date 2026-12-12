#include "controller/mcstructurevolumesource.h"

#include <QCoreApplication>
#include <QUrl>
#include <cmath>
#include <exception>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "actor.h"
#include "chunk_data_position.h"
#include "io/documentio.h"
#include "loader/blockvolumeoperator.h"
#include "mcstructure.h"
#include "nbt.h"
#include "render/voxelmesh.h"

namespace {
    std::unique_ptr<bl::nbt::compound_tag> blockEntityAtWorldPosition(const bl::nbt::compound_tag* source,
                                                                      const bl::block_pos& worldPosition) {
        if (!source) return {};
        auto copy = std::unique_ptr<bl::nbt::compound_tag>(static_cast<bl::nbt::compound_tag*>(source->copy()));
        bl::set_block_entity_pos(copy.get(), worldPosition);
        return copy;
    }

    std::shared_ptr<bl::mcstructure> buildExportStructure(const bl::mcstructure& structure, const bl::block_box& bounds, int32_t version,
                                                          bool includeEntities, bool includeAir, bool includeStructureVoid) {
        const auto origin = structure.origin();
        const bl::block_pos newOrigin = origin + bounds.min_pos;
        bl::mcstructure_builder builder({bounds.size_x(), bounds.size_y(), bounds.size_z()}, newOrigin, version);

        for (int layer = 0; layer < static_cast<int>(structure.layer_count()); ++layer) {
            for (int x = bounds.min_pos.x; x < bounds.max_pos.x; ++x) {
                for (int y = bounds.min_pos.y; y < bounds.max_pos.y; ++y) {
                    for (int z = bounds.min_pos.z; z < bounds.max_pos.z; ++z) {
                        const int32_t idx = structure.block_index(layer, x, y, z);
                        if (idx < 0) continue;
                        const auto* entry = structure.palette_entry_at(static_cast<size_t>(idx));
                        if (!entry || !entry->tag) continue;
                        if (!includeAir && bl::is_air_block_name(entry->name)) continue;
                        if (!includeStructureVoid && bl::is_structure_void_block_name(entry->name)) continue;
                        if (bl::is_unknown_block_name(entry->name)) continue;
                        builder.set_block(layer, bl::block_pos{x, y, z} - bounds.min_pos, entry->tag);
                    }
                }
            }
        }

        // Block entities belong to their blocks and are independent of the actor option.
        const auto& blockEntities = structure.block_entities();
        for (size_t i = 0; i < blockEntities.size(); ++i) {
            const auto* entity = blockEntities[i];
            if (!entity) continue;
            const auto pos = structure.block_entity_local_position(i);
            if (!bounds.contains(pos)) continue;
            const auto newLocalPos = pos - bounds.min_pos;
            const auto newWorldPos = newOrigin + newLocalPos;
            auto adjustedEntity = blockEntityAtWorldPosition(entity, newWorldPos);
            builder.set_block_entity(newLocalPos, adjustedEntity.get());
        }

        if (includeEntities) {
            for (const auto* entity : structure.entities()) {
                const auto worldPosition = bl::actor::position_from_nbt(entity);
                if (!worldPosition) continue;
                const auto localPosition = bl::block_pos{static_cast<int>(std::floor(worldPosition->x - origin.x)),
                                                         static_cast<int>(std::floor(worldPosition->y - origin.y)),
                                                         static_cast<int>(std::floor(worldPosition->z - origin.z))};
                if (!bounds.contains(localPosition)) continue;
                builder.add_entity(entity);
            }
        }

        return std::make_shared<bl::mcstructure>(builder.build());
    }

    std::shared_ptr<const bl::mcstructure> parseBytes(const QByteArray& raw, QString& error) {
        if (raw.isEmpty()) {
            error = QCoreApplication::translate("BlockVolumeController", "Invalid or unsupported mcstructure file.");
            return {};
        }
        const auto data = std::span(reinterpret_cast<const byte_t*>(raw.constData()), static_cast<size_t>(raw.size()));
        return std::make_shared<const bl::mcstructure>(bl::parse_mcstructure(data));
    }

    std::shared_ptr<const bl::mcstructure> requestStructure(const BlockVolumeRequest& request, QString& error) {
        if (const auto* root = std::get_if<std::shared_ptr<const bl::nbt::compound_tag>>(&request)) {
            if (!*root) {
                error = QCoreApplication::translate("BlockVolumeController", "Invalid or unsupported mcstructure file.");
                return {};
            }
            return std::make_shared<const bl::mcstructure>(bl::parse_mcstructure(**root));
        }
        if (const auto* raw = std::get_if<QByteArray>(&request)) return parseBytes(*raw, error);
        if (const auto* url = std::get_if<QUrl>(&request)) {
            const auto read = io::DocumentIo::readAll(*url);
            if (!read.ok()) {
                error = QCoreApplication::translate("BlockVolumeController", "Could not read the structure: %1").arg(read.error);
                return {};
            }
            return parseBytes(read.data, error);
        }
        error = QCoreApplication::translate("BlockVolumeController", "Invalid or unsupported mcstructure file.");
        return {};
    }
}  // namespace

BlockVolumeLoadResult McstructureVolumeSource::load(const BlockVolumeRequest& request,
                                                    const std::function<void(int)>& reportProgress) const {
    return loadStructure(request, reportProgress);
}

bool McstructureVolumeSource::validate(const QByteArray& raw, QString& error) {
    try {
        auto structure = parseBytes(raw, error);
        if (!structure) return false;
        if (structure->size_x() <= 0 || structure->size_y() <= 0 || structure->size_z() <= 0) {
            error = QCoreApplication::translate("BlockVolumeController", "Invalid or unsupported mcstructure file.");
            return false;
        }
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = QCoreApplication::translate("BlockVolumeController", "Could not read the structure: %1")
                    .arg(QString::fromUtf8(exception.what()));
        return false;
    }
}

BlockVolumeLoadResult McstructureVolumeSource::loadStructure(const BlockVolumeRequest& request,
                                                             const std::function<void(int)>& reportProgress) {
    BlockVolumeLoadResult result;
    try {
        reportProgress(5);
        auto structure = requestStructure(request, result.error);
        if (!structure) return result;
        reportProgress(30);
        if (structure->size_x() <= 0 || structure->size_y() <= 0 || structure->size_z() <= 0) {
            result.error = QCoreApplication::translate("BlockVolumeController", "Invalid or unsupported mcstructure file.");
            return result;
        }
        reportProgress(45);
        const auto origin = structure->origin();
        auto scene = VoxelSceneData::fromGrid(VoxelGrid::fromMcstructure(*structure), QVector3D(origin.x, origin.y, origin.z));
        if (!scene) {
            result.error = QCoreApplication::translate("BlockVolumeController", "Invalid or unsupported mcstructure file.");
            return result;
        }
        auto volume = std::make_shared<BlockVolume>();
        volume->scene = std::move(scene);
        volume->structure = std::move(structure);
        result.volume = std::move(volume);
        reportProgress(100);
    } catch (const std::exception& error) {
        result.volume.reset();
        result.error =
            QCoreApplication::translate("BlockVolumeController", "Could not read the structure: %1").arg(QString::fromUtf8(error.what()));
    }
    return result;
}

std::string McstructureVolumeSource::exportStructure(const BlockVolume& volume, const bl::block_box& selection,
                                                     const StructureExportOptions& options) const {
    const auto& structure = volume.structure;
    if (!structure || !selection.is_valid()) return {};
    const auto gridBounds = bl::block_box::from_min_and_size({0, 0, 0}, structure->size_x(), structure->size_y(), structure->size_z());
    const auto bounds = selection.normalized().intersected(gridBounds);
    if (!bounds.is_valid()) return {};
    const auto exported = buildExportStructure(*structure, bounds, options.useNewFormat ? 2 : 1, options.includeEntities,
                                               options.includeAir, options.includeStructureVoid);
    return exported->serialize();
}
