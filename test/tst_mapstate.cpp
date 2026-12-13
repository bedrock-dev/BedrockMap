// Map view state, coordinate conversion, overlays and chunk selection.

#include <QSignalSpy>
#include <QtTest>

#include "model/mapviewstate.h"
#include "support/testsupport.h"

class TstMapState : public QObject {
    Q_OBJECT

   private slots:
    void camera_zoomPan() {
        MapViewState state;
        state.setViewportSize(QSize(800, 600));
        QSignalSpy changed(&state, &MapViewState::viewChanged);

        QCOMPARE(state.scale(), MapViewState::DEFAULT_SCALE);
        state.setScale(128.0, QPointF(400, 300));
        QCOMPARE(state.scale(), 128.0);
        QVERIFY(changed.count() >= 1);

        const bl::chunk_pos anchor(0, 0, 0);
        const QPointF view_before = state.chunkPosToViewPos(anchor);
        const QPointF delta(1.0, -0.5);
        state.translate(delta);
        QCOMPARE(state.chunkPosToViewPos(anchor), view_before + delta * state.scale());
    }

    void blockAt_conversion() {
        MapViewState state;
        state.setViewportSize(QSize(800, 600));
        const QSize viewport(800, 600);

        QCOMPARE(state.chunkPosAt(QPointF(640, 320), viewport), bl::chunk_pos(10, 5, 0));
        QCOMPARE(state.blockPosAt(QPointF(640, 320), viewport), QPoint(160, 80));

        state.setDim(MapRenderOptions::Nether);
        QCOMPARE(state.chunkPosAt(QPointF(0, 0), viewport), bl::chunk_pos(0, 0, MapRenderOptions::Nether));

        const bl::chunk_pos chunk(3, -2, MapRenderOptions::Nether);
        const QPointF view = state.chunkPosToViewPos(chunk);
        QCOMPARE(state.viewPosToChunkPos(view), chunk);
    }

    void selection_drag() {
        MapViewState state;
        QSignalSpy selection_changed(&state, &MapViewState::selectionChanged);

        state.beginSelectionDrag(bl::chunk_pos(5, 3, 0));
        QVERIFY(state.selection().isDragging());
        state.updateSelectionDrag(bl::chunk_pos(3, 5, 0));
        QCOMPARE(state.selection().dragRect(), QRect(3, 3, 3, 3));
        state.finishSelectionDrag();

        QVERIFY(!state.selection().isDragging());
        QCOMPARE(state.selection().chunkCount(), 9);
        QVERIFY(state.selection().contains(QPoint(4, 4)));
        QCOMPARE(selection_changed.count(), 1);

        state.setSelectionMode(ChunkSelection::Mode::Subtract);
        state.beginSelectionDrag(bl::chunk_pos(4, 4, 0));
        state.finishSelectionDrag();
        QCOMPARE(state.selection().chunkCount(), 8);
        QVERIFY(!state.selection().contains(QPoint(4, 4)));

        state.clearSelection();
        QVERIFY(state.selection().isEmpty());
    }

    void mapFilter_options() {
        MapRenderOptions options;
        options.reset();
        QCOMPARE(options.dim, MapRenderOptions::OverWorld);
        QCOMPARE(options.layer, MapRenderOptions::Terrain);
        QVERIFY(options.getOther(MapRenderOptions::Grid));
        QVERIFY(!options.getOther(MapRenderOptions::SlimeChunk));

        QVERIFY(options.toggleOther(MapRenderOptions::SlimeChunk));
        QVERIFY(options.getOther(MapRenderOptions::SlimeChunk));
        QVERIFY(!options.toggleOther(MapRenderOptions::SlimeChunk));

        options.setLayer(MapRenderOptions::Biome);
        options.setDim(MapRenderOptions::TheEnd);
        QCOMPARE(options.layer, MapRenderOptions::Biome);
        QCOMPARE(options.dim, MapRenderOptions::TheEnd);
    }

    void chunkCoords_index() { QSKIP("Covered by world chunk-key indexing tests."); }
    void voxelSelection() { QSKIP("Not implemented"); }
};

QTEST_MAIN(TstMapState)
#include "tst_mapstate.moc"
