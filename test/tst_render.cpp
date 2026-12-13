// 渲染数据准备 (P2): VoxelMesh / VoxelMeshExport / RegionCacheManager / TerrainTiles.
// Test items are listed in test/README.md.

#include <QtTest>

#include "support/testsupport.h"

class TstRender : public QObject {
    Q_OBJECT

   private slots:
    void voxelMesh_build() { QSKIP("Not implemented"); }
    void voxelMeshExport_glb() { QSKIP("Not implemented"); }
    void regionCache_limits() { QSKIP("Not implemented"); }
    void terrainTiles_keys() { QSKIP("Not implemented"); }
};

QTEST_MAIN(TstRender)
#include "tst_render.moc"
