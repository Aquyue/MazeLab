#include "gui/MainWindow.h"
#include "gui/MazeSetup.h"
#include "gui/MazeView.h"
#include "gui/NewMazeDialog.h"
#include "gui/GenerationPreviewWidget.h"
#include "gui/GenerationStructureView.h"
#include "gui/GameTheme.h"
#include <QPlainTextEdit>
#include <QToolButton>
#include <QFrame>
#include <QRadioButton>
#include "gui/GenerationComparePanel.h"
#include "gui/AlgorithmComparePanel.h"
#include "gui/PlaybackController.h"
#include "common/MazeIO.h"
#include "search/SearchService.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QTableWidget>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QTimer>
#include <QDir>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace mazelab;
#define REQUIRE(x)                                                                                 \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(std::string(#x) + " at line " + std::to_string(__LINE__));    \
    } while (false)
template <class T> T* child(QObject& parent, const char* name) {
    auto* w = parent.findChild<T*>(name);
    REQUIRE(w);
    return w;
}
template <class F> void until(F condition, int timeout = 12000) {
    QElapsedTimer elapsed;
    elapsed.start();
    while (!condition()) {
        if (elapsed.elapsed() > timeout)
            throw std::runtime_error("UI wait timed out");
        QTest::qWait(5);
    }
}
void invoke(QObject& object, const char* method) {
    REQUIRE(QMetaObject::invokeMethod(&object, method, Qt::DirectConnection));
}
std::string snapshot(const ReplayState& s) {
    std::ostringstream out;
    out << s.expanded << '|' << s.finished << '|' << s.truncated;
    for (const auto& e : s.discovered)
        out << "d" << e.first << ',' << e.second.keysMask << ',' << e.second.switchesMask;
    for (const auto& e : s.queue)
        out << "q" << e.stateId;
    for (const auto& e : s.stack)
        out << "s" << e.stateId;
    for (const auto& e : s.heap)
        out << "h" << e.entryId << ',' << e.priority;
    for (const auto& e : s.path)
        out << "p" << e.row << ',' << e.col;
    if (s.current)
        out << "c" << s.current->stateId << ',' << s.current->keysMask << ','
            << s.current->switchesMask;
    return out.str();
}
void englishOnly(QWidget& root) {
    for (auto* w : root.findChildren<QWidget*>())
        for (const char* property :
             {"text", "title", "windowTitle", "toolTip", "placeholderText"}) {
            const auto text = w->property(property).toString();
            for (const auto c : text)
                REQUIRE(!(c.unicode() >= 0x4e00 && c.unicode() <= 0x9fff));
        }
}
void verifyGenerationTextSize() {
    auto countBounds = [](GenerationStructureView& view, int height) {
        view.setFixedHeight(height);
        view.resize(640, height);
        QImage image(view.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        view.render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
        QRect bounds;
        // At this width, only the count is drawn in the left 120 logical pixels.
        for (int row = 0; row < image.height(); ++row)
            for (int col = 0; col < 120; ++col) {
                const auto pixel = image.pixel(col, row);
                if (qAlpha(pixel) > 128 && qRed(pixel) > 110)
                    bounds |= QRect(col, row, 1, 1);
            }
        return bounds;
    };
    GenerationReplayState state;
    state.components = 332;
    state.heap.resize(3);
    for (bool prim : {false, true}) {
        GenerationStructureView view(prim);
        view.setFrame(&state, nullptr);
        const auto compact = countBounds(view, 110);
        const auto regular = countBounds(view, 132);
        REQUIRE(!compact.isEmpty() && !regular.isEmpty());
        REQUIRE(std::abs(compact.width() - regular.width()) <= 1);
        REQUIRE(std::abs(compact.height() - regular.height()) <= 1);
    }
}
void verifyGenerationVisuals() {
    verifyGenerationTextSize();
    NewMazeDialog dialog;dialog.resize(1280,720);dialog.show();
    child<QLineEdit>(dialog,"seedLineEdit")->setText("1069000479");
    until([&]{return dialog.previewReady();});
    auto* preview=child<GenerationPreviewWidget>(dialog,"generationPreview");preview->pause();
    const auto captures=QStringLiteral(MAZELAB_CAPTURE_DIR)+"/generation-ui-"+QApplication::platformName()+"-"+qEnvironmentVariable("QT_SCALE_FACTOR","1");
    QDir().mkpath(captures);
    auto capture=[&](const QString& name){QApplication::processEvents();REQUIRE(dialog.grab().save(captures+"/"+name+".png"));};
    REQUIRE(child<QLabel>(dialog,"generationPageTitle")->font().family()==GameTheme::pixelFontFamily());
    for(const auto name:{"kruskalAlgorithmTitle","primAlgorithmTitle","kruskalModuleTitle","primModuleTitle"})
        REQUIRE(child<QLabel>(dialog,name)->font().family()==GameTheme::pixelFontFamily());
    REQUIRE(child<QLabel>(dialog,"generationConfigSummary")->text().contains("20 × 20"));
    REQUIRE(child<QLabel>(dialog,"generationConfigSummary")->text().contains("Normal"));
    REQUIRE(child<QLabel>(dialog,"generationSeedSummary")->text().contains("1069000479"));
    REQUIRE(!child<QFrame>(dialog,"mazeSettingsPanel")->isVisible());
    REQUIRE(!child<QLabel>(dialog,"comparisonSummaryLabel")->isVisible());
    preview->reset();capture("initial-1280x720");
    auto* left=child<QWidget>(dialog,"kruskalGenerationMap");auto* right=child<QWidget>(dialog,"primGenerationMap");
    const auto batch=dialog.previewBatch();const auto revision=dialog.requestRevision();
    QTest::mouseClick(right,Qt::LeftButton);REQUIRE(preview->selected()==1);
    REQUIRE(dialog.previewBatch()==batch && dialog.requestRevision()==revision && !preview->playing());
    QTest::mouseClick(left,Qt::LeftButton);REQUIRE(preview->selected()==0);
    for(auto name:{"generationPlay","generationStep","generationReset","generationSkip"})REQUIRE(!child<QPushButton>(dialog,name)->icon().isNull());
    auto* dsu=child<GenerationStructureView>(dialog,"kruskalDsuView");auto* heap=child<GenerationStructureView>(dialog,"primHeapView");
    child<QComboBox>(dialog,"generationSyncMode")->setCurrentIndex(1);
    auto seekKind=[&](int side,StepKind kind,bool compression=false) {
        const auto& events=batch->tracks[side].events;
        for(std::size_t i=0;i<events.size();++i) if(events[i].kind==kind) {
            const auto* u=std::get_if<UnionPayload>(&events[i].payload);
            if(compression && (!u || u->oldParent==u->element))continue;
            preview->seek(static_cast<int>(i+1));return &events[i];
        }
        return static_cast<const StepEvent*>(nullptr);
    };
    REQUIRE(seekKind(0,StepKind::FindStart));REQUIRE(dsu->operation()=="Find Root");
    const auto* merge=seekKind(0,StepKind::UnionDone);REQUIRE(merge);
    const auto u=std::get<UnionPayload>(merge->payload);
    REQUIRE(dsu->displayedDsuNodes()==std::vector<std::size_t>({u.element,u.newParent}));
    REQUIRE(dsu->operation()=="Union");capture("union");
    const auto* compression=seekKind(0,StepKind::ParentChange,true);REQUIRE(compression);
    REQUIRE(dsu->operation()=="Path Compression");capture("path-compression");
    REQUIRE(seekKind(0,StepKind::RejectEdge));REQUIRE(dsu->operation()=="Edge Rejected");capture("rejected-edge");
    for(auto kind:{StepKind::HeapPush,StepKind::HeapPop,StepKind::HeapSwap}) {
        REQUIRE(seekKind(1,kind));
        const auto& actual=preview->timeline().states[1].heap;
        const auto shown=heap->displayedHeapEntries();REQUIRE(shown.size()==std::min<std::size_t>(3,actual.size()));
        for(std::size_t i=0;i<shown.size();++i)REQUIRE(shown[i]==actual[i].entryId);
        REQUIRE(heap->operation().contains("adjusting"));
    }
    // Full inspectors must preserve all entries and never resize the paired canvases.
    preview->seek(900);const auto originalSize=left->size();
    child<QPushButton>(dialog,"kruskalDetailsButton")->click();
    REQUIRE(child<QDialog>(dialog,"kruskalDetails")->isVisible());
    REQUIRE(child<QPlainTextEdit>(dialog,"kruskalDsu")->toPlainText().contains("[399]"));
    REQUIRE(child<QPlainTextEdit>(dialog,"kruskalDsu")->toPlainText().contains("Root A:"));
    auto* dsuText = child<QPlainTextEdit>(dialog, "kruskalDsu");
    REQUIRE(dsuText->font().family() == QApplication::font().family());
    REQUIRE(dsuText->palette().color(QPalette::Text) == QColor("#242833"));
    REQUIRE(dsuText->palette().color(QPalette::Base) == QColor("#FFFFFF"));
    REQUIRE(left->size()==originalSize);
    REQUIRE(child<QDialog>(dialog,"kruskalDetails")->grab().save(captures+"/dsu-details.png"));
    child<QPushButton>(dialog,"kruskalDetailsButton")->click();
    child<QPushButton>(dialog,"primDetailsButton")->click();
    const auto& array=preview->timeline().states[1].heap;REQUIRE(array.size()>8);
    auto* heapText = child<QPlainTextEdit>(dialog, "primHeap");
    REQUIRE(heapText->palette().color(QPalette::Text) == QColor("#242833"));
    REQUIRE(heapText->palette().color(QPalette::Base) == QColor("#FFFFFF"));
    const auto text = heapText->toPlainText();
    REQUIRE(text.contains(QString("[%1]").arg(array.size()-1)));
    REQUIRE(child<QLabel>(dialog,"primDetailsSummary")->text().contains("Candidate:"));
    REQUIRE(text.contains("Heap Array") && text.contains("Last Pop"));
    REQUIRE(right->size()==originalSize);
    REQUIRE(child<QDialog>(dialog,"primDetails")->grab().save(captures+"/heap-details.png"));
    child<QPushButton>(dialog,"primDetailsButton")->click();
    child<QComboBox>(dialog,"generationSyncMode")->setCurrentIndex(0);preview->seek(175);
    for(const auto size:{QSize(760,540),QSize(1280,720),QSize(1920,1080)}) {
        dialog.resize(size);QTest::qWait(25);
        std::cout<<"GENERATION size requested "<<size.width()<<"x"<<size.height()<<" actual "<<dialog.width()<<"x"<<dialog.height()<<" min "<<dialog.minimumWidth()<<"x"<<dialog.minimumHeight()<<"\n";
        // The offscreen checks exercise exact logical viewport sizes. Native Windows
        // clamps oversized windows to the physical monitor and applies its minimum metrics.
        if(QApplication::platformName()=="offscreen") REQUIRE(dialog.size()==size);
        else REQUIRE(dialog.width()>=dialog.minimumWidth() && dialog.height()>=dialog.minimumHeight());
        REQUIRE(std::abs(left->width()-right->width())<=1 && left->height()==right->height());
        REQUIRE(left->height()>=110);
        const QRect mapBounds(left->mapTo(&dialog,QPoint(0,0)),left->size());
        const auto* action=child<QWidget>(dialog,"kruskalGenerationAction");
        const QRect actionBounds(action->mapTo(&dialog,QPoint(0,0)),action->size());
        const QRect graphBounds(dsu->mapTo(&dialog,QPoint(0,0)),dsu->size());
        REQUIRE(mapBounds.bottom()<actionBounds.top());REQUIRE(actionBounds.bottom()<graphBounds.top());
        const auto* detail=child<QWidget>(dialog,"kruskalDetailsButton");
        REQUIRE(graphBounds.bottom()<detail->mapTo(&dialog,QPoint(0,0)).y());
        std::vector<QRect> controls;
        for(auto name:{"generationPlay","generationStep","generationReset","generationSyncMode","generationTimeline","generationSpeed","generationSkip","cancelGenerationButton","confirmGenerateButton"}) {
            auto* widget=child<QWidget>(dialog,name);QRect box(widget->mapTo(&dialog,QPoint(0,0)),widget->size());
            REQUIRE(dialog.rect().contains(box));
            for(const auto& previous:controls)REQUIRE(!previous.intersects(box));controls.push_back(box);
        }
        capture(QString("middle-%1x%2").arg(size.width()).arg(size.height()));
    }
    dialog.resize(1280,720);preview->skipToEnd();capture("complete-1280x720");
    REQUIRE(preview->timeline().states[0].components==1 && preview->timeline().states[1].finished);
    // Open the actual popup, edit real controls and verify the summary is bound to config.
    child<QToolButton>(dialog,"generationSettingsButton")->click();
    REQUIRE(child<QSpinBox>(dialog,"rowsSpinBox")->isVisible());
    child<QComboBox>(dialog,"difficultyComboBox")->setCurrentIndex(3);
    child<QSpinBox>(dialog,"rowsSpinBox")->setValue(12);child<QSpinBox>(dialog,"colsSpinBox")->setValue(16);
    child<QLineEdit>(dialog,"seedLineEdit")->setText("42");
    child<QComboBox>(dialog,"comparisonModeComboBox")->setCurrentIndex(1);
    REQUIRE(!child<QPushButton>(dialog,"confirmGenerateButton")->isEnabled());
    REQUIRE(child<QLabel>(dialog,"generationConfigSummary")->text().contains("12 × 16"));
    REQUIRE(child<QToolButton>(dialog,"generationInputModeButton")->text()=="Same Weights");
    capture("settings-open");
    REQUIRE(child<QFrame>(dialog,"mazeSettingsPanel")->grab().save(captures+"/settings-panel.png"));
    child<QPushButton>(dialog,"generationSettingsDoneButton")->click();
    until([&]{return dialog.previewReady();});preview->pause();
    REQUIRE(dialog.previewBatch()->input.seed==42 && dialog.previewBatch()->input.rows==12);
    REQUIRE(!child<QFrame>(dialog,"mazeSettingsPanel")->isVisible());
    dialog.reject();
    std::cout<<"PASS generation UI real DSU/heap binding, complete Details, shared font, settings popup, card selection, responsive controls and state captures\n";
}
void verifyGenerationPreview() {
    NewMazeDialog dialog;
    dialog.show();
    auto* difficulty=child<QComboBox>(dialog,"difficultyComboBox");
    auto* rows=child<QSpinBox>(dialog,"rowsSpinBox");auto* cols=child<QSpinBox>(dialog,"colsSpinBox");
    auto* seed=child<QLineEdit>(dialog,"seedLineEdit");auto* use=child<QPushButton>(dialog,"confirmGenerateButton");
    auto* preview=child<GenerationPreviewWidget>(dialog,"generationPreview");
    difficulty->setCurrentIndex(3);rows->setValue(12);cols->setValue(16);seed->clear();
    until([&]{return dialog.previewReady();});preview->pause();
    const auto batch=dialog.previewBatch();const auto resolved=dialog.config().seed;
    REQUIRE(!seed->text().isEmpty() && seed->text().toUInt()==resolved);
    REQUIRE(dialog.config().seed==resolved && dialog.config().seed==resolved);
    const auto revision=dialog.requestRevision();
    child<QRadioButton>(dialog,"selectPrim")->click();
    REQUIRE(dialog.previewBatch()==batch && dialog.requestRevision()==revision);
    REQUIRE(dialog.config().seed==resolved && use->text()=="Use Prim" && use->isEnabled());
    REQUIRE(sameBaseWalls(*dialog.selectedResult()->maze,*batch->tracks[1].result.maze));
    preview->reset();preview->step();until([&]{return !preview->playing();});
    REQUIRE(preview->timeline().states[0].accepted==1 && preview->timeline().states[1].accepted==1);
    preview->play();QTest::qWait(100);preview->pause();const auto paused=preview->timeline().positions;
    QTest::qWait(60);REQUIRE(preview->timeline().positions==paused);
    child<QSlider>(dialog,"generationTimeline")->setValue(50);
    REQUIRE(preview->timeline().states[0].accepted==50 && preview->timeline().states[1].accepted==50);
    child<QComboBox>(dialog,"generationSyncMode")->setCurrentIndex(1);
    preview->step();REQUIRE(preview->timeline().positions[0]==1 && preview->timeline().positions[1]==1);
    preview->skipToEnd();
    for(int s=0;s<2;++s) REQUIRE(sameBaseWalls(*preview->timeline().states[s].maze,*batch->tracks[s].result.maze));
    preview->reset();REQUIRE(dialog.previewBatch()==batch && dialog.config().seed==resolved);
    // Editing invalidates adoption immediately. Coalesced requests cannot publish stale results.
    seed->setText("4294967296");REQUIRE(!use->isEnabled() && !dialog.previewBatch());
    QTest::qWait(350);REQUIRE(!dialog.previewReady());
    REQUIRE(child<QLabel>(dialog,"comparisonSummaryLabel")->text().contains("InvalidInput"));
    rows->setValue(60);cols->setValue(60);seed->setText("21");QTest::qWait(305);
    rows->setValue(12);cols->setValue(16);seed->setText("42");
    child<QComboBox>(dialog,"comparisonModeComboBox")->setCurrentIndex(1);
    REQUIRE(!use->isEnabled());until([&]{return dialog.previewReady();});preview->pause();
    REQUIRE(dialog.previewBatch()->input.seed==42 && dialog.previewBatch()->input.rows==12);
    REQUIRE(sameBaseWalls(*dialog.previewBatch()->tracks[0].result.maze,*dialog.previewBatch()->tracks[1].result.maze));
    const auto captures=QStringLiteral(MAZELAB_CAPTURE_DIR)+"/"+QApplication::platformName()+"-"+qEnvironmentVariable("QT_SCALE_FACTOR","1");
    QDir().mkpath(captures);
    for(auto size:{QSize(1200,660),QSize(1600,920)}){
        dialog.resize(size);preview->seek(600);QTest::qWait(30);englishOnly(dialog);
        const auto* left=child<QWidget>(dialog,"kruskalGenerationMap");const auto* right=child<QWidget>(dialog,"primGenerationMap");
        REQUIRE(std::abs(left->width()-right->width())<=1 && left->height()==right->height());
        REQUIRE(left->height()>=110 && left->width()>250);
        REQUIRE(dialog.rect().contains(use->mapTo(&dialog,use->rect().bottomRight())));
        REQUIRE(dialog.grab().save(captures+QString("/new-maze-%1x%2.png").arg(size.width()).arg(size.height())));
    }
    const auto beforeRandom=dialog.requestRevision();child<QPushButton>(dialog,"randomSeedButton")->click();
    REQUIRE(dialog.requestRevision()>beforeRandom && !use->isEnabled());
    dialog.reject();QTest::qWait(350);REQUIRE(!dialog.previewReady());
    // Cancel immediately after the debounce starts the REAL generation thread.
    // Connections run in registration order, so prepare() has started the worker first.
    auto* closing = new NewMazeDialog;
    child<QComboBox>(*closing,"difficultyComboBox")->setCurrentIndex(3);
    child<QSpinBox>(*closing,"rowsSpinBox")->setValue(60);
    child<QSpinBox>(*closing,"colsSpinBox")->setValue(60);
    bool cancelledWhileStarting = false;
    for(auto* timer : closing->findChildren<QTimer*>()) if(timer->isSingleShot()) {
        QObject::connect(timer,&QTimer::timeout,closing,[&] {
            cancelledWhileStarting=true;
            closing->reject();
        });
    }
    until([&] { return cancelledWhileStarting; });
    REQUIRE(!closing->previewReady());
    delete closing;
    // Both sides have equivalent limits; a failed side cannot retain the old map.
    RunLimits limits;limits.timeoutMs=0;
    NewMazeDialog limited(nullptr,false,limits);until([&]{return limited.previewReady();});
    for(const auto& track:limited.previewBatch()->tracks)REQUIRE(track.result.status==GenerationStatus::ResourceLimit && !track.result.maze);
    REQUIRE(!child<QPushButton>(limited,"confirmGenerateButton")->isEnabled());limited.reject();
    limits={};limits.maxTraceEvents=8;
    NewMazeDialog truncated(nullptr,false,limits);
    child<QComboBox>(truncated,"difficultyComboBox")->setCurrentIndex(3);
    until([&]{return truncated.previewReady();});
    auto* trace=child<GenerationPreviewWidget>(truncated,"generationPreview");trace->skipToEnd();
    REQUIRE(trace->timeline().states[0].incomplete && trace->timeline().states[1].incomplete);
    REQUIRE(truncated.selectedResult() && child<QPushButton>(truncated,"confirmGenerateButton")->isEnabled());
    truncated.reject();
    std::cout << "PASS generation preview controls, stale requests, trace limits, equal maps and captures\n";
}
void verifyMazeSetup() {
    // Use the setup preview on startup and when replacing an existing map.
    MainWindow window;
    window.resize(1280, 720);
    window.show();
    auto* setup = child<MazeSetup>(window, "mazeSetup");
    auto* view = child<MazeView>(window, "mazeView");
    auto* generate = child<QPushButton>(*setup, "generateSetupMaze");
    auto* use = child<QPushButton>(*setup, "useSetupMaze");
    auto* rows = child<QSpinBox>(*setup, "setupRows");
    auto* cols = child<QSpinBox>(*setup, "setupColumns");
    auto* seed = child<QLineEdit>(*setup, "setupSeed");
    auto* generator = child<QComboBox>(*setup, "setupGenerator");
    auto* mechanicsBox = child<QCheckBox>(*setup, "setupMechanics");
    const auto captures = QStringLiteral(MAZELAB_CAPTURE_DIR);
    REQUIRE(setup->isVisible() && !view->mazeSnapshot());
    REQUIRE(rows->maximum() == 60 && cols->maximum() == 60);
    englishOnly(window);
    REQUIRE(window.grab().save(captures + "/maze-setup-1280x720.png"));
    seed->setText("4294967296");
    generate->click();
    REQUIRE(child<QLabel>(*setup, "setupStatus")->text().contains("unsigned 32-bit"));
    REQUIRE(seed->text() == "4294967296" && !view->mazeSnapshot());
    rows->setValue(10);
    cols->setValue(10);
    seed->setText("42");
    for (int side = 0; side < 2; ++side) {
        for (bool mechanics : {false, true}) {
            if (!setup->isVisible())
                child<QPushButton>(window, "newMazeButton")->click();
            REQUIRE(seed->text() == "42" && rows->value() == 10);
            generator->setCurrentIndex(side);
            mechanicsBox->setChecked(mechanics);
            generate->click();
            until([&] { return use->isVisible(); });
            auto* preview = child<GenerationPreviewWidget>(*setup, "generationPreview");
            if (!mechanics) {
                preview->pause();
                preview->seek(35);
                for (const auto size : {QSize(760, 540), QSize(1920, 1080)}) {
                    window.resize(size);
                    QApplication::processEvents();
                    const auto name = QString("/setup-preview-%1-%2.png")
                                          .arg(side == 0 ? "kruskal" : "prim").arg(window.width());
                    REQUIRE(window.grab().save(captures + name));
                }
                window.resize(1280, 720);
            }
            const auto& track = preview->timeline().preview()->tracks[side];
            REQUIRE(track.result.maze && !track.events.empty());
            auto selected = *track.result.maze;
            use->click();
            REQUIRE(view->mazeSnapshot() && sameBaseWalls(selected, *view->mazeSnapshot()));
            REQUIRE(view->mazeSnapshot()->seed == 42);
            REQUIRE(view->mazeSnapshot()->specials().size() == (mechanics ? 8 : 0));
            REQUIRE(child<QLabel>(window, "mapSummary")->text().contains("2D Maze"));
        }
    }
    const auto previous = MazeIO::serialize(*view->mazeSnapshot());
    child<QPushButton>(window, "newMazeButton")->click();
    child<QPushButton>(*setup, "cancelSetup")->click();
    REQUIRE(!setup->isVisible() && previous == MazeIO::serialize(*view->mazeSnapshot()));
    child<QPushButton>(window, "newMazeButton")->click();
    child<QPushButton>(*setup, "select3DMaze")->click();
    REQUIRE(rows->maximum() == 30 && cols->maximum() == 30);
    REQUIRE(window.grab().save(captures + "/maze-setup-3d-1280x720.png"));
    mechanicsBox->setChecked(false);
    seed->clear();
    generate->click();
    until([&] { return !setup->isVisible(); });
    const auto first = view->mazeSnapshot();
    REQUIRE(first && first->floors() == 4 && first->validateBase());
    REQUIRE(child<QLabel>(window, "mapSummary")->text().contains("× 4 Floors"));
    REQUIRE(child<QPushButton>(window, "enter3DButton")->isVisible());
    REQUIRE(window.grab().save(captures + "/explore-3d-1280x720.png"));
    for (auto* floor : window.findChildren<QPushButton*>("floorTab"))
        if (floor->text() == "Floor 3")
            floor->click();
    REQUIRE(view->floor() == 2);
    child<QPushButton>(window, "labTab")->click();
    REQUIRE(view->floor() == first->start.floor);
    REQUIRE(!child<QPushButton>(window, "performanceAnalysisButton")->isVisible());
    REQUIRE(!child<QPushButton>(window, "compareButton")->isVisible());
    REQUIRE(child<QPushButton>(window, "runButton")->text() == "Run && Open 3D View");
    REQUIRE(window.grab().save(captures + "/lab-3d-1280x720.png"));
    child<QPushButton>(window, "exploreTab")->click();
    REQUIRE(view->floor() == 2);
    child<QPushButton>(window, "newMazeButton")->click();
    REQUIRE(seed->text().isEmpty());
    generate->click();
    until([&] { return !setup->isVisible(); });
    REQUIRE(view->mazeSnapshot()->seed != first->seed);
    window.close();
    std::cout<<"PASS generation preview controls, seeds, stale requests, trace limits, equal maps, captures and exact adoption\n";
}
void verifyMechanismFeedback(const QString& tempPath) {
    Maze maze(3,8); maze.start={1,0}; maze.goal={1,7}; maze.generator="Manual";
    for(int c=0;c<7;++c) maze.openPassage({1,c},{1,c+1});
    maze.openPassage({1,1},{0,1}); maze.openPassage({1,3},{2,3});
    maze.openPassage({0,7},{1,7});
    maze.setSpecial({SpecialKind::Key,{0,1},0});
    maze.setSpecial({SpecialKind::Door,{1,2},0});
    maze.setSpecial({SpecialKind::Switch,{2,3},0});
    maze.setSpecial({SpecialKind::Gate,{1,4},0});
    maze.setSpecial({SpecialKind::Trap,{1,5},0,4});
    maze.setSpecial({SpecialKind::Portal,{1,6},0});
    maze.setSpecial({SpecialKind::Portal,{0,7},0});
    const auto path=tempPath+"/feedback.maze.json";
    REQUIRE(MazeIO::save(maze,path));
    MainWindow window; window.resize(1280,720); window.show();
    window.activateWindow(); QApplication::setActiveWindow(&window);
    REQUIRE(window.loadMazeFile(path));
    auto* view=child<MazeView>(window,"mazeView");
    auto* controller=child<PlaybackController>(window,"playbackController");
    auto* lab=child<QPushButton>(window,"labTab");
    auto* explore=child<QPushButton>(window,"exploreTab");
    GameController oracle; oracle.loadMaze(maze);
    view->pauseFeedback(true); // deterministic keyframes; no sleep-based effect assertions.
    const auto captures=QStringLiteral(MAZELAB_CAPTURE_DIR)+"/feedback-"+QApplication::platformName();
    QDir().mkpath(captures);
    auto capture=[&](const QString& name) { QApplication::processEvents(); REQUIRE(window.grab().save(captures+"/"+name+".png")); };
    auto move=[&](Direction d, Qt::Key key) {
        const auto result=oracle.move(d);
        QApplication::processEvents();
        window.activateWindow(); QApplication::setActiveWindow(&window); window.setFocus();
        QTest::keyClick(&window,key);
        if (child<QLabel>(window,"stepsValue")->text().toULongLong()!=oracle.steps())
            std::cerr << "Move mismatch: map=" << view->mazeSnapshot()->generator << " direction="
                      << static_cast<int>(d) << " expected=" << oracle.steps() << " actual="
                      << child<QLabel>(window,"stepsValue")->text().toStdString() << " status="
                      << window.statusBar()->currentMessage().toStdString() << "\n";
        REQUIRE(child<QLabel>(window,"stepsValue")->text().toULongLong()==oracle.steps());
        REQUIRE(child<QLabel>(window,"costValue")->text().toLongLong()==oracle.totalCost());
        REQUIRE(view->displayedKeys()==oracle.state().keysMask);
        REQUIRE(view->displayedSwitches()==oracle.state().switchesMask);
        return result;
    };
    move(Direction::Right,Qt::Key_Right);
    REQUIRE(!move(Direction::Right,Qt::Key_Right));
    REQUIRE(view->feedback() && view->feedback()->text=="Requires Key 1");
    view->advanceFeedback(60); capture("locked-door");
    REQUIRE(!move(Direction::Right,Qt::Key_Right));
    REQUIRE(view->feedbackProgress()>0); // repeated blocked key does not restart shake
    REQUIRE(!move(Direction::Down,Qt::Key_Down)); REQUIRE(!view->feedback());
    move(Direction::Up,Qt::Key_Up);
    REQUIRE(view->feedback() && view->feedback()->kind==FeedbackKind::Key);
    REQUIRE(!child<QLabel>(window,"inventoryIcons")->pixmap().isNull());
    REQUIRE(child<QLabel>(window,"inventoryLabel")->text()=="Key 1"); capture("key-inventory");
    move(Direction::Down,Qt::Key_Down); move(Direction::Up,Qt::Key_Up);
    REQUIRE(!view->feedback()); // no second collection
    move(Direction::Down,Qt::Key_Down); move(Direction::Right,Qt::Key_Right);
    move(Direction::Right,Qt::Key_Right); move(Direction::Down,Qt::Key_Down);
    REQUIRE(view->feedback() && view->feedback()->on); capture("switch-gate-opening");
    move(Direction::Up,Qt::Key_Up); move(Direction::Down,Qt::Key_Down);
    REQUIRE(view->feedback() && !view->feedback()->on); capture("switch-gate-closing");
    move(Direction::Up,Qt::Key_Up); REQUIRE(!move(Direction::Right,Qt::Key_Right));
    REQUIRE(view->feedback() && view->feedback()->text=="Activate Switch 1");
    move(Direction::Down,Qt::Key_Down); move(Direction::Up,Qt::Key_Up);
    move(Direction::Right,Qt::Key_Right); move(Direction::Right,Qt::Key_Right);
    REQUIRE(view->feedback() && view->feedback()->text=="+4 Cost");
    view->advanceFeedback(200); capture("trap-cost");
    move(Direction::Right,Qt::Key_Right);
    REQUIRE(view->feedback() && view->feedback()->entered==Position({1,6}) &&
            view->feedback()->after==Position({0,7})); capture("portal-entry-exit");
    move(Direction::Down,Qt::Key_Down); REQUIRE(oracle.won());
    child<QPushButton>(window,"restartButton")->click();
    REQUIRE(!view->feedback() && view->displayedKeys()==0);
    lab->click();
    for(int a=0;a<5;++a) {
        child<QComboBox>(window,"algorithmComboBox")->setCurrentIndex(a);
        auto* run=child<QPushButton>(window,"runButton"); run->click();
        until([&]{return run->isEnabled() && controller->size()>0;});
        controller->pause(); controller->seek(0);
        bool seenKey=false, seenPortal=false, seenTrap=false, seenSwitch=false;
        std::size_t keyPosition=0;
        while(controller->position()<controller->size()) {
            controller->stepForward();
            const auto& state=controller->state(); const auto viewed=state.viewedState();
            REQUIRE(!viewed || (view->displayedKeys()==viewed->keysMask &&
                                view->displayedSwitches()==viewed->switchesMask));
            if(view->feedback()) {
                auto kind=view->feedback()->kind;
                if(kind==FeedbackKind::Key) {
                    seenKey=true; keyPosition=controller->position();
                    REQUIRE(state.transition && state.transition->afterState->keysMask);
                    if(a==0 && !state.finalPath) capture("lab-key-transition");
                }
                if(kind==FeedbackKind::Portal) seenPortal=true;
                if(kind==FeedbackKind::Trap) seenTrap=true;
                if(kind==FeedbackKind::Switch) seenSwitch=true;
            }
        }
        REQUIRE(seenKey && seenPortal && seenTrap && seenSwitch);
        REQUIRE(controller->state().finished && view->displayedKeys()==1 && view->displayedSwitches()==1);
        controller->seek(keyPosition);
        REQUIRE(!view->feedback());
        const auto masks=std::make_pair(view->displayedKeys(),view->displayedSwitches());
        controller->seek(keyPosition-1); controller->stepForward();
        REQUIRE(view->feedback());
        REQUIRE(masks==std::make_pair(view->displayedKeys(),view->displayedSwitches()));
        const auto progress=view->feedbackProgress();
        controller->pause(); REQUIRE(view->feedbackProgress()==progress);
        explore->click(); REQUIRE(!view->feedback() && view->displayedKeys()==0);
        lab->click(); REQUIRE(!view->feedback());
        controller->reset(); REQUIRE(view->displayedKeys()==0 && view->displayedSwitches()==0);
    }
    explore->click(); invoke(window,"requestHint");
    until([&]{return child<QPushButton>(window,"hintButton")->isEnabled();});
    REQUIRE(!view->feedback() && view->displayedKeys()==0);
    for (int generator=0;generator<2;++generator) {
        invoke(window, "newMaze");
        auto* setup = child<MazeSetup>(window, "mazeSetup");
        child<QSpinBox>(*setup, "setupRows")->setValue(10);
        child<QSpinBox>(*setup, "setupColumns")->setValue(10);
        child<QComboBox>(*setup, "setupGenerator")->setCurrentIndex(generator);
        child<QLineEdit>(*setup, "setupSeed")->setText("42");
        child<QCheckBox>(*setup, "setupMechanics")->setChecked(true);
        child<QPushButton>(*setup, "generateSetupMaze")->click();
        auto* use = child<QPushButton>(*setup, "useSetupMaze");
        until([&] { return use->isVisible(); });
        use->click();
        auto generated=*view->mazeSnapshot();
        REQUIRE(generated.rows()==10 && generated.cols()==10 && generated.specials().size()==8);
        RunControl solveControl;
        auto solution=SearchService::solve(generated,{},solveControl);
        REQUIRE(solution.status==SearchStatus::Success);
        oracle.loadMaze(generated);
        bool seenKey = false, seenSwitch = false;
        view->pauseFeedback(true);
        const QString prefix=generator==0 ? "Kruskal42-" : "Prim42-";
        for(const auto& step:solution.moves) {
            const auto d=step.entered.row<step.from.pos.row ? Direction::Up :
                         step.entered.row>step.from.pos.row ? Direction::Down :
                         step.entered.col<step.from.pos.col ? Direction::Left : Direction::Right;
            const auto key=d==Direction::Up ? Qt::Key_Up : d==Direction::Down ? Qt::Key_Down :
                           d==Direction::Left ? Qt::Key_Left : Qt::Key_Right;
            REQUIRE(move(d,key));
            const auto expected = feedbackForMove(generated, step);
            REQUIRE(bool(view->feedback()) == bool(expected));
            if (expected) {
                const auto actual = view->feedback()->kind;
                REQUIRE(actual == expected->kind);
                seenKey |= actual == FeedbackKind::Key;
                seenSwitch |= actual == FeedbackKind::Switch;
                capture(prefix + QString::number(static_cast<int>(actual)));
            }
        }
        // The fixture above exercises optional traps and portals. Generated solutions
        // may legitimately avoid them, but must still use both mandatory controls.
        REQUIRE(seenKey && seenSwitch);
        REQUIRE(oracle.won());
        lab->click();
        child<QComboBox>(window,"algorithmComboBox")->setCurrentIndex(0);
        auto* run=child<QPushButton>(window,"runButton"); run->click();
        until([&]{return run->isEnabled() && controller->size()>0;});
        controller->pause(); controller->seek(0);
        bool captured=false;
        while(controller->position()<controller->size()) {
            controller->stepForward();
            if(!captured && view->feedback() && view->feedback()->kind==FeedbackKind::Switch) {
                capture(prefix+"lab-switch"); captured=true;
            }
        }
        REQUIRE(captured && view->displayedKeys()==1 && view->displayedSwitches()==1);
        explore->click(); REQUIRE(oracle.won());
    }
    window.close();
    std::cout<<"PASS mechanism feedback, real movement costs, five-algorithm branch state, seek and cleanup\n";
}
void verifyPerformanceAnalysisCaptures(const Maze& maze) {
    AlgorithmComparePanel dialog(maze, nullptr, SearchState{maze.start, 0, 0});
    dialog.resize(1540, 900);
    dialog.show();
    QTest::qWait(40);
    const auto captures = QStringLiteral(MAZELAB_CAPTURE_DIR) + "/performance-analysis";
    QDir().mkpath(captures);
    REQUIRE(dialog.grab().save(captures + "/performance-initial.png"));
    child<QPushButton>(dialog, "runComparisonButton")->click();
    until([&] { return child<QPushButton>(dialog, "exportComparisonCsvButton")->isEnabled(); });
    auto* results = child<QTableWidget>(dialog, "performanceResultsTable");
    REQUIRE(results->rowCount() == 5);
    for (int row = 0; row < 5; ++row)
        REQUIRE(results->item(row, 8)->text() != "Not run");
    REQUIRE(dialog.grab().save(captures + "/performance-results.png"));
    auto* scroll = child<QScrollArea>(dialog, "analysisScrollArea");
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    QTest::qWait(30);
    REQUIRE(dialog.grab().save(captures + "/performance-path-previews.png"));
    dialog.resize(1280, 720);
    scroll->verticalScrollBar()->setValue(0);
    QTest::qWait(30);
    REQUIRE(dialog.grab().save(captures + "/performance-1280x720.png"));
    std::cout << "PASS Performance Analysis five-algorithm results, scroll and visual captures\n";
}
int main(int argc, char** argv) {
    std::cout.setf(std::ios::unitbuf);
    std::cerr.setf(std::ios::unitbuf);
    std::cout << "START GUI verification\n";
    QApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    try {
        // Seeking is checked against independent replays of real solver event prefixes.
        const auto input =
            MazeIO::load(QStringLiteral(MAZELAB_SOURCE_DIR "/data/demo_mechanics.maze.json"));
        REQUIRE(input && input.maze);
        for (int a = 0; a < 5; ++a) {
            std::vector<StepEvent> trace;
            RunControl run;
            SolveConfig c;
            c.algorithm = static_cast<SolveAlgorithm>(a);
            auto result = SearchService::solve(*input.maze, c, run,
                                               [&](const StepEvent& e) { trace.push_back(e); });
            REQUIRE(result.status == SearchStatus::Success);
            PlaybackController controller;
            controller.setEvents(trace);
            for (auto target : {trace.size(), trace.size() / 3, std::size_t(0), trace.size() / 2,
                                trace.size() - 1, trace.size()}) {
                controller.seek(target);
                ReplayState expected;
                for (std::size_t i = 0; i < target; ++i)
                    expected.apply(trace[i]);
                REQUIRE(snapshot(controller.state()) == snapshot(expected));
                REQUIRE(controller.position() == target);
            }
            controller.reset();
            controller.setSpeed(16);
            controller.start();
            QTest::qWait(80);
            controller.pause();
            REQUIRE(controller.position() > 1);
            controller.stepForward();
            REQUIRE(!controller.isPlaying());
        }
        std::cout << "PASS real five-algorithm trace seeking, replay identity and speed\n";
        verifyGenerationVisuals();
        verifyGenerationPreview();
        verifyMazeSetup();
        verifyMechanismFeedback(temp.path());
        verifyPerformanceAnalysisCaptures(*input.maze);
        std::cout << "START production MainWindow\n";
        MainWindow window;
        window.resize(1280, 720);
        window.show();
        window.activateWindow();
        QTest::qWait(50);
        auto* view = child<MazeView>(window, "mazeView");
        auto* controller = child<PlaybackController>(window, "playbackController");
        auto* explore = child<QPushButton>(window, "exploreTab");
        auto* lab = child<QPushButton>(window, "labTab");
        REQUIRE(explore->isChecked());
        REQUIRE(!view->mazeSnapshot());
        REQUIRE(window.loadMazeFile(QStringLiteral(MAZELAB_SOURCE_DIR "/data/demo_perfect.maze.json")));
        REQUIRE(view->mazeSnapshot());
        const auto initial = MazeIO::serialize(*view->mazeSnapshot());
        QTest::keyClick(&window, Qt::Key_D);
        REQUIRE(child<QLabel>(window, "stepsValue")->text() == "1");
        lab->click();
        explore->click();
        REQUIRE(child<QLabel>(window, "stepsValue")->text() == "1");
        child<QPushButton>(window, "restartButton")->click();
        REQUIRE(child<QLabel>(window, "stepsValue")->text() == "0");
        REQUIRE(initial == MazeIO::serialize(*view->mazeSnapshot()));
        std::cout << "PASS initial preview, movement, preserved game state and same-map restart\n";
        REQUIRE(window.loadMazeFile(
            QStringLiteral(MAZELAB_SOURCE_DIR "/data/demo_mechanics.maze.json")));
        const auto savePath = temp.path() + "/roundtrip.maze.json";
        REQUIRE(window.saveMazeFile(savePath));
        REQUIRE(window.loadMazeFile(savePath));
        REQUIRE(!window.loadMazeFile(temp.path() + "/missing.maze.json"));
        REQUIRE(view->mazeSnapshot());
        // Exercise the actual More-menu file-dialog handlers with real files.
        std::cout << "START actual file dialogs\n";
        const auto dialogPath = temp.path() + "/dialog.maze.json";
        QTimer::singleShot(200, [&] {
            auto* d = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (!d)
                return;
            d->setDirectory(QFileInfo(dialogPath).absolutePath());
            QTimer::singleShot(100, d, [d, dialogPath] {
                child<QLineEdit>(*d, "fileNameEdit")->setText(QFileInfo(dialogPath).fileName());
                QMetaObject::invokeMethod(d, "accept");
            });
        });
        invoke(window, "saveMaze");
        std::cout << "Save status: " << window.statusBar()->currentMessage().toStdString()
                  << "\nFiles: " << QDir(temp.path()).entryList(QDir::Files).join("|").toStdString()
                  << "\n";
        REQUIRE(QFile::exists(dialogPath));
        QTimer::singleShot(200, [&] {
            auto* d = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (!d)
                return;
            d->setDirectory(QFileInfo(dialogPath).absolutePath());
            QTimer::singleShot(100, d, [d, dialogPath] {
                child<QLineEdit>(*d, "fileNameEdit")->setText(QFileInfo(dialogPath).fileName());
                QMetaObject::invokeMethod(d, "accept");
            });
        });
        invoke(window, "openMaze");
        std::cout << "PASS JSON save/open dialogs, roundtrip and failed-load preservation\n";
        auto* algorithm = child<QComboBox>(window, "algorithmComboBox");
        auto* runButton = child<QPushButton>(window, "runButton");
        lab->click();
        for (int a = 0; a < 5; ++a) {
            algorithm->setCurrentIndex(a);
            runButton->click();
            until([&] { return runButton->isEnabled() && controller->size() > 0; });
            controller->pause();
            controller->seek(controller->size() / 4);
            REQUIRE(controller->state().path.empty());
            child<QSlider>(window, "timelineSlider")
                ->setValue(static_cast<int>(controller->size()));
            REQUIRE(controller->position() == controller->size());
            REQUIRE(controller->state().finished);
            REQUIRE(!controller->state().path.empty());
            child<QPushButton>(window, "resetButton")->click();
            REQUIRE(controller->position() == 0 && controller->state().path.empty());
        }
        std::cout << "PASS five searches, live structures, delayed final path, seek and reset\n";
        // Playback position and performance results survive tab changes.
        runButton->click();
        until([&] { return runButton->isEnabled() && controller->size() > 0; });
        controller->seek(controller->size() / 2);
        const auto playbackPosition = controller->position();
        child<QPushButton>(window, "performanceAnalysisButton")->click();
        auto* performance = window.findChild<AlgorithmComparePanel*>();
        REQUIRE(performance && performance->isVisible() && !performance->isWindow());
        child<QPushButton>(*performance, "runComparisonButton")->click();
        until([&] { return child<QPushButton>(*performance, "exportComparisonCsvButton")->isEnabled(); });
        auto* table = child<QTableWidget>(*performance, "performanceResultsTable");
        REQUIRE(table->horizontalHeaderItem(7)->text() == "Total Cost");
        for (int row = 0; row < 5; ++row) {
            const SolveAlgorithm benchmarkOrder[]{SolveAlgorithm::BfsRecursive,
                SolveAlgorithm::BfsIterative, SolveAlgorithm::DfsRecursive,
                SolveAlgorithm::DfsIterative, SolveAlgorithm::AStar};
            const auto algorithm = benchmarkOrder[row];
            RunControl control;
            const auto expected = SearchService::solve(*view->mazeSnapshot(), {algorithm, {}}, control);
            REQUIRE(expected.status == SearchStatus::Success);
            REQUIRE(table->item(row, 6)->text().toULongLong() == expected.steps);
            REQUIRE(table->item(row, 7)->text().toLongLong() == expected.totalCost);
        }
        const auto csvDir = temp.path() + "/csv";
        REQUIRE(QDir().mkpath(csvDir));
        QString exportMessage;
        QTimer::singleShot(60, [&] {
            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            REQUIRE(dialog);
            dialog->setDirectory(csvDir);
            child<QLineEdit>(*dialog, "fileNameEdit")->setText(csvDir);
            QTimer::singleShot(100, [&] {
                if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                    exportMessage = message->windowTitle() + " " + message->text();
                    message->accept();
                }
            });
            QMetaObject::invokeMethod(dialog, "accept");
        });
        child<QPushButton>(*performance, "exportComparisonCsvButton")->click();
        const auto csv = QDir(temp.path() + "/csv").entryList({"*.csv"}, QDir::Files);
        if (csv.isEmpty())
            std::cerr << "Export response: " << exportMessage.toStdString() << '\n';
        REQUIRE(!csv.isEmpty());
        REQUIRE(exportMessage.startsWith("Export complete"));
        for (const auto& name : csv) {
            if (!name.contains("search"))
                continue;
            QFile samples(temp.path() + "/csv/" + name);
            REQUIRE(samples.open(QIODevice::ReadOnly));
            REQUIRE(samples.readLine().contains("totalCost"));
        }
        explore->click();
        lab->click();
        REQUIRE(performance->isVisible() && table->item(0, 8)->text() == "Success");
        child<QPushButton>(window, "searchVisualizationButton")->click();
        REQUIRE(controller->position() == playbackPosition);
        // A completed or cancelled older task must never overwrite a replacement.
        runButton->click();
        explore->click();
        QTest::qWait(30);
        REQUIRE(explore->isChecked());
        invoke(window, "requestHint");
        child<QPushButton>(window, "restartButton")->click();
        QTest::qWait(30);
        REQUIRE(child<QLabel>(window, "stepsValue")->text() == "0");
        invoke(window, "requestHint");
        lab->click();
        QTest::qWait(30);
        REQUIRE(lab->isChecked());
        std::cout << "PASS switching and restart while search/hint tasks are pending\n";
        // New-maze dialog must show the actual preset size, and custom must retain user dimensions.
        NewMazeDialog dialog(&window);
        auto* difficulty = child<QComboBox>(dialog, "difficultyComboBox");
        auto* rows = child<QSpinBox>(dialog, "rowsSpinBox");
        auto* cols = child<QSpinBox>(dialog, "colsSpinBox");
        difficulty->setCurrentIndex(0);
        REQUIRE(rows->value() == 10 && !rows->isEnabled());
        difficulty->setCurrentIndex(2);
        REQUIRE(rows->value() == 30 && !cols->isEnabled());
        difficulty->setCurrentIndex(3);
        rows->setValue(12);
        cols->setValue(16);
        child<QLineEdit>(dialog, "seedLineEdit")->setText("7654");
        REQUIRE(dialog.config().rows == 12 && dialog.config().cols == 16 &&
                dialog.config().seed == 7654);
        REQUIRE(!dialog.includeMechanics());
        englishOnly(dialog);
        auto* setup = child<MazeSetup>(window, "mazeSetup");
        auto createMaze = [&](bool mechanics, const QString& seed, int generator = 0) {
            invoke(window, "newMaze");
            child<QSpinBox>(*setup, "setupRows")->setValue(12);
            child<QSpinBox>(*setup, "setupColumns")->setValue(16);
            child<QLineEdit>(*setup, "setupSeed")->setText(seed);
            child<QComboBox>(*setup, "setupGenerator")->setCurrentIndex(generator);
            child<QCheckBox>(*setup, "setupMechanics")->setChecked(mechanics);
            child<QPushButton>(*setup, "generateSetupMaze")->click();
            auto* use = child<QPushButton>(*setup, "useSetupMaze");
            until([&] { return use->isVisible(); });
            use->click();
            REQUIRE(view->mazeSnapshot()->rows() == 12 && view->mazeSnapshot()->cols() == 16);
        };
        createMaze(false, "7654");
        const auto fixed = MazeIO::serialize(*view->mazeSnapshot());
        createMaze(false, "7654");
        REQUIRE(fixed == MazeIO::serialize(*view->mazeSnapshot()));
        createMaze(false, "");
        const auto randomSeed = view->mazeSnapshot()->seed;
        createMaze(false, "");
        REQUIRE(view->mazeSnapshot()->seed != randomSeed);
        createMaze(false, "7654", 1);
        REQUIRE(view->mazeSnapshot()->generator == "Prim");
        createMaze(true, "7654");
        REQUIRE(!view->mazeSnapshot()->specials().empty());
        const auto beforeFailedGeneration = MazeIO::serialize(*view->mazeSnapshot());
        invoke(window, "newMaze");
        child<QSpinBox>(*setup, "setupRows")->setValue(1);
        child<QSpinBox>(*setup, "setupColumns")->setValue(30);
        child<QLineEdit>(*setup, "setupSeed")->setText("42");
        child<QCheckBox>(*setup, "setupMechanics")->setChecked(true);
        child<QPushButton>(*setup, "generateSetupMaze")->click();
        until([&] { return child<QLabel>(*setup, "setupStatus")->text().contains("Generation failed"); });
        REQUIRE(setup->isVisible() && child<QSpinBox>(*setup, "setupRows")->value() == 1);
        REQUIRE(child<QLineEdit>(*setup, "setupSeed")->text() == "42");
        REQUIRE(MazeIO::serialize(*view->mazeSnapshot()) == beforeFailedGeneration);
        child<QPushButton>(*setup, "cancelSetup")->click();
        std::cout
            << "PASS impossible staged layout reports failure and preserves the old GUI map\n";

        std::cout
            << "PASS presets, custom size, fixed/random seeds and validated mechanism generation\n";
        explore->click();
        window.activateWindow();
        QApplication::setActiveWindow(&window);
        QTest::qWait(20);
        auto maze = *view->mazeSnapshot();
        SolveConfig c;
        c.algorithm = SolveAlgorithm::AStar;
        RunControl control;
        auto solution = SearchService::solve(maze, c, control);
        REQUIRE(solution.status == SearchStatus::Success);
        for (const auto& move : solution.moves) {
            const auto delta = Position{move.entered.row - move.from.pos.row,
                                        move.entered.col - move.from.pos.col};
            const auto key = delta.row < 0   ? Qt::Key_Up
                             : delta.row > 0 ? Qt::Key_Down
                             : delta.col < 0 ? Qt::Key_Left
                                             : Qt::Key_Right;
            QTest::keyClick(&window, key);
        }
        std::cout << "Game replay: " << child<QLabel>(window, "stepsValue")->text().toStdString()
                  << " / " << solution.steps << " steps; "
                  << window.statusBar()->currentMessage().toStdString() << "\n";
        REQUIRE(child<QLabel>(window, "victoryLabel")->isVisible());
        REQUIRE(child<QLabel>(window, "costValue")->text().toLongLong() == solution.totalCost);
        child<QPushButton>(window, "restartButton")->click();
        REQUIRE(!child<QLabel>(window, "victoryLabel")->isVisible());
        invoke(window, "requestHint");
        until([&] { return child<QPushButton>(window, "hintButton")->isEnabled(); });
        std::cout << "PASS real mechanism game replay, victory, cost and hint\n";
        invoke(window, "showComparison");
        auto* compare = window.findChild<GenerationComparePanel*>();
        REQUIRE(compare);
        englishOnly(*compare);
        for (int mode = 0; mode < 2; ++mode) {
            child<QComboBox>(*compare, "comparisonModeComboBox")->setCurrentIndex(mode);
            until([&] { return compare->previewReady(); });
            REQUIRE(child<QLabel>(*compare, "comparisonSummaryLabel")->text().contains("Identical Walls"));
            child<GenerationPreviewWidget>(*compare,"generationPreview")->skipToEnd();
            REQUIRE(child<GenerationPreviewWidget>(*compare,"generationPreview")->timeline().ended());
        }
        const auto generationCapture = QStringLiteral(MAZELAB_CAPTURE_DIR) + "/generation-compare.png";
        REQUIRE(compare->grab().save(generationCapture));
        REQUIRE(compare->isVisible() && !compare->isWindow());
        REQUIRE(child<QSpinBox>(*compare, "rowsSpinBox")->value() == view->mazeSnapshot()->rows());
        REQUIRE(child<QSpinBox>(*compare, "colsSpinBox")->value() == view->mazeSnapshot()->cols());
        auto candidate = *compare->previewBatch()->tracks[1].result.maze;
        child<QPushButton>(*compare, "usePrimMaze")->click();
        until([&] { return view->mazeSnapshot()->generator == "Prim"; });
        REQUIRE(sameBaseWalls(candidate, *view->mazeSnapshot()));
        REQUIRE(view->mazeSnapshot()->generator == "Prim" && controller->size() == 0);
        std::cout << "PASS embedded generation comparison in both modes and exact adoption\n";
        const auto captures = QStringLiteral(MAZELAB_CAPTURE_DIR) + "/" +
                              QApplication::platformName() + "-" +
                              qEnvironmentVariable("QT_SCALE_FACTOR", "1");
        QDir().mkpath(captures);
        for (const auto size : {QSize(1280, 720), QSize(1920, 1080)}) {
            window.resize(size);
            explore->click();
            QTest::qWait(30);
            englishOnly(window);
            REQUIRE(view->width() > 500 && view->height() > 350);
            REQUIRE(window.grab().save(
                captures + QString("/explore-%1x%2.png").arg(size.width()).arg(size.height())));
            lab->click();
            algorithm->setCurrentIndex(0);
            runButton->click();
            until([&] { return runButton->isEnabled() && controller->size() > 0; });
            controller->pause();
            controller->seek(controller->size() / 3);
            QTest::qWait(30);
            englishOnly(window);
            REQUIRE(window.grab().save(
                captures + QString("/lab-%1x%2.png").arg(size.width()).arg(size.height())));
        }
        {
            auto* closing = new MainWindow;
            closing->show();
            REQUIRE(closing->loadMazeFile(savePath));
            invoke(*closing, "enterLabMode");
            invoke(*closing, "solveMaze");
            delete closing;
        }
        {
            auto* closing = new MainWindow;
            closing->show();
            REQUIRE(closing->loadMazeFile(savePath));
            invoke(*closing, "requestHint");
            delete closing;
        }
        {
            MainWindow pending;
            pending.show();
            REQUIRE(pending.loadMazeFile(savePath));
            auto* view = child<MazeView>(pending, "mazeView");
            const auto original = MazeIO::serialize(*view->mazeSnapshot());
            invoke(pending, "enterLabMode");
            invoke(pending, "solveMaze");
            invoke(pending, "newMaze");
            auto* setup = child<MazeSetup>(pending, "mazeSetup");
            child<QSpinBox>(*setup, "setupRows")->setValue(60);
            child<QSpinBox>(*setup, "setupColumns")->setValue(60);
            child<QPushButton>(*setup, "generateSetupMaze")->click();
            child<QPushButton>(*setup, "cancelSetup")->click();
            until([&] { return !setup->isVisible(); });
            REQUIRE(original == MazeIO::serialize(*view->mazeSnapshot()));
            invoke(pending, "enterLabMode");
            invoke(pending, "solveMaze");
            REQUIRE(pending.loadMazeFile(QStringLiteral(MAZELAB_SOURCE_DIR "/data/demo_perfect.maze.json")));
            QTest::qWait(50);
            REQUIRE(child<PlaybackController>(pending, "playbackController")->size() == 0);
        }
        {
            GenerationComparePanel pending;
            pending.show();
            child<QComboBox>(pending, "comparisonModeComboBox")->setCurrentIndex(1);
            pending.close();
        }
        std::cout << "PASS English UI, both sizes, screenshots and cancellation/close for every "
                     "worker type\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
