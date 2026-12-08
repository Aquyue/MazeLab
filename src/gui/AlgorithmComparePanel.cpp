#include "gui/AlgorithmComparePanel.h"
#include "gui/GameTheme.h"
#include <QAbstractItemView>
#include <QColor>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QThread>
#include <QVBoxLayout>
#include <QWidget>
#include <QSizePolicy>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace {
const QList<QColor> kAlgorithmColors = {QColor("#C49AFF"), QColor("#5599E8"), QColor("#55B982"),
                                        QColor("#A2C96A"), QColor("#E8BD59")};
}

class AlgorithmPathPreview final : public QWidget {
  public:
    AlgorithmPathPreview(std::optional<mazelab::Maze> maze, QColor color)
        : maze_(std::move(maze)), color_(std::move(color)) {
        setMinimumSize(260, 210);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void setPath(std::vector<mazelab::Position> path) { path_ = std::move(path); update(); }
  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.fillRect(rect(), QColor("#171b22"));
        if (!maze_) { p.setPen(QColor("#a6adba")); p.drawText(rect(), Qt::AlignCenter, "No maze loaded"); return; }
        const auto& m = *maze_;
        const double s = qMin(width() / double(m.cols()), height() / double(m.rows()));
        const double ox = (width() - s*m.cols())/2.0, oy = (height()-s*m.rows())/2.0;
        p.fillRect(QRectF(ox,oy,s*m.cols(),s*m.rows()), QColor("#252b36"));
        p.setPen(QPen(QColor("#9283b0"), qMax(1.0,s*.12),Qt::SolidLine,Qt::SquareCap));
        for(int r=0;r<m.rows();++r) for(int c=0;c<m.cols();++c) {
            const auto& t=m.cell({r,c}); const double x=ox+c*s,y=oy+r*s;
            if(t.walls&1)p.drawLine(QPointF(x,y),QPointF(x+s,y));
            if(t.walls&2)p.drawLine(QPointF(x+s,y),QPointF(x+s,y+s));
            if(t.walls&4)p.drawLine(QPointF(x,y+s),QPointF(x+s,y+s));
            if(t.walls&8)p.drawLine(QPointF(x,y),QPointF(x,y+s));
        }
        if(path_.size()>1) {
            QPainterPath path;
            for(std::size_t i=0;i<path_.size();++i) {
                QPointF center(ox+(path_[i].col+.5)*s,oy+(path_[i].row+.5)*s);
                if(i==0)path.moveTo(center);else path.lineTo(center);
            }
            p.setPen(QPen(color_,qMax(2.0,s*.34),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawPath(path);
        }
        p.setPen(Qt::NoPen); p.setBrush(QColor("#83d6a0"));
        p.drawEllipse(QRectF(ox+(m.start.col+.22)*s,oy+(m.start.row+.22)*s,s*.56,s*.56));
        p.setBrush(QColor("#edc86d"));
        p.drawRect(QRectF(ox+(m.goal.col+.2)*s,oy+(m.goal.row+.2)*s,s*.6,s*.6));
    }
  private:
    std::optional<mazelab::Maze> maze_; QColor color_; std::vector<mazelab::Position> path_;
};

class PerformanceBarChart final : public QWidget {
  public:
    explicit PerformanceBarChart(QString title) : title_(std::move(title)) {
        setMinimumHeight(220); setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        colors_=kAlgorithmColors;
        names_={"BFS Rec","BFS Iter","DFS Rec","DFS Iter","A*"};
    }
    void setValues(std::vector<std::optional<double>> values) { values_=std::move(values); update(); }
  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.fillRect(rect(),QColor("#1b222b"));
        p.setRenderHint(QPainter::Antialiasing,true); p.setPen(QColor("#e7e4db"));
        p.drawText(QRect(10,5,width()-20,24),Qt::AlignLeft|Qt::AlignVCenter,title_);
        bool any=std::any_of(values_.begin(),values_.end(),[](const auto& v){return v.has_value();});
        if(!any){p.setPen(QColor("#a6adba"));p.drawText(rect().adjusted(0,24,0,0),Qt::AlignCenter,"No experiment data");return;}

        double maxValue=0;for(const auto& v:values_)if(v)maxValue=std::max(maxValue,*v);
        if(maxValue<=0)maxValue=1; maxValue*=1.15;
        int left = 34;
        for (int tick = 0; tick <= 4; ++tick)
            left = std::max(left, p.fontMetrics().horizontalAdvance(
                                      QString::number(maxValue * tick / 4.0, 'g', 3)) + 14);
        const QRectF plot(left, 40, width() - left - 12, height() - 80);
        p.setPen(QPen(QColor("#77808c"),1));p.drawLine(plot.bottomLeft(),plot.bottomRight());p.drawLine(plot.topLeft(),plot.bottomLeft());
        for(int i=0;i<=4;++i){double y=plot.bottom()-plot.height()*i/4.0; p.setPen(QColor("#9da5b1"));p.drawText(QRectF(0,y-8,left-5,16),Qt::AlignRight|Qt::AlignVCenter,QString::number(maxValue*i/4.0,'g',3));p.setPen(QPen(QColor("#39414d"),1,Qt::DotLine));p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));}
        const double slot=plot.width()/5.0, bar=slot*.56;
        for(int i=0;i<5;++i){double x=plot.left()+i*slot+(slot-bar)/2; p.setPen(QColor("#d8dbe0"));p.drawText(QRectF(x-8,plot.bottom()+3,bar+16,18),Qt::AlignHCenter, names_[i]); if(!values_[i])continue;double h=plot.height()*(*values_[i]/maxValue);QRectF r(x,plot.bottom()-h,bar,h);p.fillRect(r,colors_[i]);p.drawText(QRectF(x-15,r.top()-19,bar+30,18),Qt::AlignHCenter,QString::number(*values_[i],'f',2));}
    }
  private: QString title_; QStringList names_; QList<QColor> colors_; std::vector<std::optional<double>> values_;
};

namespace {
using namespace mazelab;
QLabel* text(const QString& value,const char* role=nullptr){auto*l=new QLabel(value);if(role)l->setProperty("role",role);return l;}
QFrame* panel(const QString& title,QVBoxLayout*& layout){auto*f=new QFrame;f->setProperty("panel",true);layout=new QVBoxLayout(f);layout->setContentsMargins(12,9,12,10);layout->setSpacing(8);layout->addWidget(text(title,"title"));return f;}
QTableWidget* table(const QStringList& headers,int rows){auto*t=new QTableWidget(rows,headers.size());t->setHorizontalHeaderLabels(headers);t->verticalHeader()->hide();t->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);t->horizontalHeader()->setMinimumSectionSize(54);t->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);t->setEditTriggers(QAbstractItemView::NoEditTriggers);t->setSelectionMode(QAbstractItemView::NoSelection);t->setAlternatingRowColors(true);t->setWordWrap(false);t->setTextElideMode(Qt::ElideNone);t->setMinimumHeight(190);for(int r=0;r<rows;++r)t->setRowHeight(r,38);return t;}
QString statusName(SearchStatus s){switch(s){case SearchStatus::Success:return "Success";case SearchStatus::NoPath:return "No Path";case SearchStatus::Cancelled:return "Cancelled";case SearchStatus::ResourceLimit:return "Resource Limit";case SearchStatus::InvalidInput:return "Invalid Input";default:return "Error";}}
std::optional<double> median(std::vector<double> v){if(v.empty())return std::nullopt;std::sort(v.begin(),v.end());auto n=v.size();return n%2?v[n/2]:(v[n/2-1]+v[n/2])/2.0;}
const std::vector<SolveAlgorithm> algorithms={SolveAlgorithm::BfsRecursive,SolveAlgorithm::BfsIterative,SolveAlgorithm::DfsRecursive,SolveAlgorithm::DfsIterative,SolveAlgorithm::AStar};
const QStringList algorithmNames={"BFS Recursive","BFS Non-Recursive","DFS Recursive","DFS Non-Recursive","A*"};
}

AlgorithmComparePanel::AlgorithmComparePanel(std::optional<Maze> maze,QWidget* parent,std::optional<SearchState> initialState, bool embedded)
    :QDialog(parent),maze_(std::move(maze)),initialState_(std::move(initialState)){
    setObjectName("algorithmComparePanel");
    setWindowTitle("MazeLab | Performance Analysis");
    if (embedded)
        setWindowFlags(Qt::Widget);
    else {
        resize(1540, 900);
        setMinimumSize(1050, 650);
    }
    if(!initialState_&&maze_)initialState_=SearchState{maze_->start,0,0};
    auto* dialogLayout=new QVBoxLayout(this);dialogLayout->setContentsMargins(0,0,0,0);
    auto* scroll=new QScrollArea(this);scroll->setObjectName("analysisScrollArea");scroll->setWidgetResizable(true);scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget;
    content->setObjectName("analysisContent");
    auto* outer = new QVBoxLayout(content);
    outer->setContentsMargins(12, 10, 12, 14);
    outer->setSpacing(10);
    auto* header = new QHBoxLayout;
    header->addWidget(text("PERFORMANCE ANALYSIS", "pageTitle"));
    header->addStretch();
    runButton_ = new QPushButton("Run Comparison");
    runButton_->setObjectName("runComparisonButton");
    runButton_->setProperty("primary", true);
    stopButton_ = new QPushButton("Stop");
    stopButton_->setObjectName("stopComparisonButton");
    exportButton_ = new QPushButton("Export CSV");
    exportButton_->setObjectName("exportComparisonCsvButton");
    for (auto* button : {runButton_, stopButton_, exportButton_})
        header->addWidget(button);
    outer->addLayout(header);

    QVBoxLayout* setupLayout = nullptr;
    auto* setup = panel("COMPARISON SETUP", setupLayout);
    auto* overview = new QHBoxLayout;
    overview->setSpacing(14);
    auto* thumb = new AlgorithmPathPreview(maze_, QColor("#a979ff"));
    thumb->setFixedSize(116, 105);
    overview->addWidget(thumb);
    const auto mazeInfo = maze_ ? QString("%1 × %2 · %3 · Seed %4\nStart (%5, %6)   Goal (%7, %8)")
                                     .arg(maze_->rows()).arg(maze_->cols())
                                     .arg(QString::fromStdString(maze_->generator)).arg(maze_->seed)
                                     .arg(maze_->start.row).arg(maze_->start.col)
                                     .arg(maze_->goal.row).arg(maze_->goal.col)
                               : QString("No maze loaded");
    auto* map = text(mazeInfo, "compareSetupInfo");
    map->setWordWrap(true);
    overview->addWidget(map, 2);
    auto* settings = text("Initial state\nWarm-up runs: 1\nMeasurement runs: 10", "compareSetupInfo");
    overview->addWidget(settings, 1);
    auto* progressLayout = new QVBoxLayout;
    progressLayout->addStretch();
    progressLabel_ = text("Ready");
    progressLabel_->setWordWrap(true);
    progressLayout->addWidget(progressLabel_);
    progressBar_ = new QProgressBar;
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    progressLayout->addWidget(progressBar_);
    progressLayout->addStretch();
    overview->addLayout(progressLayout, 1);
    setupLayout->addLayout(overview);
    outer->addWidget(setup);
    auto* grid=new QGridLayout;grid->setHorizontalSpacing(12);grid->setVerticalSpacing(12);
    QVBoxLayout* perfLayout=nullptr;auto* perf=panel("ALGORITHM PERFORMANCE",perfLayout);tableStatus_=text("No experiment has been run yet.","benchmarkNote");perfLayout->addWidget(tableStatus_);resultsTable_=table({"Algorithm","Time (ms)","Aux Memory (KB)","Discovered","Expanded","Frontier Peak","Path Length","Total Cost","Result"},5);resultsTable_->setObjectName("performanceResultsTable");
    resultsTable_->setMinimumHeight(246);
    const int resultWidths[]{170, 90, 145, 110, 104, 122, 113, 100, 130};
    for (int i = 0; i < 9; ++i)
        resultsTable_->setColumnWidth(i, resultWidths[i]);
    resultsTable_->horizontalHeader()->setStretchLastSection(true);
    for(int i=0;i<5;++i){QStringList vals={algorithmNames[i],"—","—","—","—","—","—","—","Not run"};for(int c=0;c<vals.size();++c)resultsTable_->setItem(i,c,new QTableWidgetItem(vals[c]));}perfLayout->addWidget(resultsTable_);grid->addWidget(perf,0,0,1,2);
    QVBoxLayout* chartsLayout=nullptr;auto* charts=panel("PERFORMANCE CHARTS",chartsLayout);auto* chartRow=new QVBoxLayout;timeChart_=new PerformanceBarChart("Execution Time (ms)");memoryChart_=new PerformanceBarChart("Auxiliary Memory Estimate (KB)");chartRow->addWidget(timeChart_);chartRow->addWidget(memoryChart_);chartsLayout->addLayout(chartRow);grid->addWidget(charts,1,0);
    QVBoxLayout* analysisLayout=nullptr;auto* analysis=panel("ANALYSIS & COMPLEXITY",analysisLayout);analysisLayout->addWidget(text("RESULT SUMMARY","subtitle"));summaryLabel_=text("Run an experiment to see the fastest algorithm, lowest memory estimate, shortest-path guarantee, and search efficiency.","compareSummary");summaryLabel_->setWordWrap(true);summaryLabel_->setTextFormat(Qt::RichText);analysisLayout->addWidget(summaryLabel_);analysisLayout->addSpacing(8);analysisLayout->addWidget(text("THEORETICAL COMPLEXITY","subtitle"));auto* complexity=table({"Algorithm","Time Complexity","Space Complexity"},5);complexity->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);complexity->setMinimumHeight(236);QStringList tc={"O(V + E)","O(V + E)","O(V + E)","O(V + E)","O((V + E) log V)"};for(int i=0;i<5;++i){complexity->setItem(i,0,new QTableWidgetItem(algorithmNames[i]));complexity->setItem(i,1,new QTableWidgetItem(tc[i]));complexity->setItem(i,2,new QTableWidgetItem("O(V)"));QFont math("Cambria",12);math.setItalic(true);complexity->item(i,1)->setFont(math);complexity->item(i,2)->setFont(math);}analysisLayout->addWidget(complexity);grid->addWidget(analysis,1,1);
    grid->setColumnStretch(0,62);grid->setColumnStretch(1,38);grid->setRowStretch(0,1);grid->setRowStretch(1,1);outer->addLayout(grid);
    QVBoxLayout* pathLayout=nullptr;auto* paths=panel("FINAL PATH PREVIEWS",pathLayout);pathLayout->addWidget(text("Final paths use the representative successful measured run for each algorithm.","muted"));auto* pathGrid=new QGridLayout;pathGrid->setHorizontalSpacing(12);pathGrid->setVerticalSpacing(12);
    for(int i=0;i<5;++i){auto* card=new QFrame;card->setProperty("metric",true);auto* cl=new QVBoxLayout(card);cl->setContentsMargins(10,9,10,10);cl->setSpacing(7);auto* name=text(algorithmNames[i],"subtitle");name->setStyleSheet(QString("color:%1;font-size:14pt;font-weight:600").arg(kAlgorithmColors[i].name()));cl->addWidget(name);auto* meta=new QHBoxLayout;auto* len=text("Path Length: —","muted");auto* state=text("Not run","muted");pathLengthLabels_.push_back(len);pathStatusLabels_.push_back(state);len->setWordWrap(true);state->setWordWrap(true);meta->addWidget(len);meta->addStretch();meta->addWidget(state);cl->addLayout(meta);auto* preview=new AlgorithmPathPreview(maze_,kAlgorithmColors[i]);preview->setObjectName(QString("pathPreview_%1").arg(i));pathPreviews_.push_back(preview);cl->addWidget(preview,1);pathGrid->addWidget(card,i<3?0:1,i<3?i:i-3);}
    for(int c=0;c<3;++c)pathGrid->setColumnStretch(c,1);pathGrid->setRowStretch(0,1);pathGrid->setRowStretch(1,1);pathLayout->addLayout(pathGrid);outer->addWidget(paths);dialogLayout->addWidget(scroll);scroll->setWidget(content);
    setBusy(false);
    connect(runButton_, &QPushButton::clicked, this, &AlgorithmComparePanel::startComparison);
    connect(stopButton_, &QPushButton::clicked, this, [this] {
        if (control_)
            control_->cancel();
        stopButton_->setEnabled(false);
        progressLabel_->setText("Cancelling…");
    });
    connect(exportButton_, &QPushButton::clicked, this, [this] {
        if (!result_)
            return;
        QFileDialog dialog(this, "Export benchmark CSV");
        dialog.setOption(QFileDialog::DontUseNativeDialog);
        dialog.setOption(QFileDialog::ShowDirsOnly);
        dialog.setFileMode(QFileDialog::Directory);
        if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
            return;
        const auto directory = dialog.selectedFiles().first();
        const auto exported = BenchmarkRunner::exportCsv(*result_, directory);
        if (exported.success)
            QMessageBox::information(this, "Export complete",
                                     QString("Exported %1 files to:\n%2")
                                         .arg(exported.paths.size()).arg(directory));
        else
            QMessageBox::critical(this, "Export failed", QString::fromStdString(exported.message));
    });
    GameTheme::apply(this);
    setStyleSheet(styleSheet() + QStringLiteral(R"QSS(
QWidget#analysisContent { background:#171b22; }
QProgressBar { border:1px solid #766B4A; border-radius:4px; background:#1B2430; text-align:center; }
QProgressBar::chunk { background:#a47c3f; }
#algorithmComparePanel QLabel[role="compareSectionTitle"] { color:#EBC66F; font-size:14pt; font-weight:600; }
#algorithmComparePanel QLabel[role="compareSetupInfo"] { color:#D5D9E2; font-size:12pt; }
#algorithmComparePanel QLabel[role="benchmarkNote"] { color:#9AA8B8; font-size:11pt; }
#algorithmComparePanel QLabel[role="compareSummary"] { color:#D5D9E2; font-size:12pt; }
)QSS"));
    summaryLabel_->setMinimumHeight(190);
}
AlgorithmComparePanel::~AlgorithmComparePanel() {
    if (control_)
        control_->cancel();
    if (worker_) {
        disconnect(worker_, nullptr, this, nullptr);
        worker_->wait();
        delete worker_;
    }
}
void AlgorithmComparePanel::reject() {
    if (isWindow())
        QDialog::reject();
}

void AlgorithmComparePanel::setBusy(bool busy){const bool running=busy&&worker_&&worker_->isRunning();runButton_->setEnabled(!busy&&maze_.has_value());stopButton_->setEnabled(running);exportButton_->setEnabled(result_.has_value());}
void AlgorithmComparePanel::startComparison(){
    if(worker_||!maze_||!initialState_)return;result_.reset();setBusy(true);tableStatus_->setText("Running five algorithms on the same maze…");progressLabel_->setText("Starting benchmark…");progressBar_->setValue(0);exportButton_->setEnabled(false);
    for(int i=0;i<5;++i){for(int c=1;c<9;++c)resultsTable_->item(i,c)->setText(c==8?"Running":"—");pathPreviews_[i]->setPath({});pathLengthLabels_[i]->setText("Path Length: —");pathStatusLabels_[i]->setText("Running");}
    BenchmarkConfig config;config.taskType=BenchmarkTask::Search;config.searchAlgorithms=algorithms;config.warmupRuns=1;config.measuredRuns=10;BenchmarkCase item;item.caseId="current_maze";item.maze=*maze_;item.initialState=*initialState_;config.searchCases.push_back(std::move(item));
    control_ = std::make_shared<RunControl>();
    auto output = std::make_shared<BenchmarkResult>();
    auto* thread = QThread::create([this, output, control = control_, config = std::move(config)] {
        *output = BenchmarkRunner::run(config, *control, [this](const BenchmarkProgress& progress) {
            QMetaObject::invokeMethod(this, [this, progress] {
                updateProgress(progress.completed, progress.total, progress.warmup,
                               QString::fromStdString(progress.algorithm));
            }, Qt::QueuedConnection);
        });
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, output, thread] {
        worker_ = nullptr;
        thread->deleteLater();
        applyResult(std::move(*output));
    });
    thread->start();
    setBusy(true);
}
void AlgorithmComparePanel::updateProgress(std::size_t done,std::size_t total,bool warmup,const QString& algo){progressBar_->setValue(total?int(done*100/total):0);progressLabel_->setText(QString("%1/%2 · %3%4").arg(done).arg(total).arg(algo).arg(warmup?" · warm-up":""));}
void AlgorithmComparePanel::applyResult(BenchmarkResult result){result_=std::move(result);worker_=nullptr;control_.reset();setBusy(false);const bool cancelled=result_->status==SearchStatus::Cancelled;tableStatus_->setText(cancelled?"Experiment cancelled; completed measured samples are shown.":result_->status==SearchStatus::Success?"Experiment complete · median of successful measured runs; memory is estimated auxiliary bytes, not process memory.":QString("Experiment ended: %1").arg(QString::fromStdString(result_->message)));progressLabel_->setText(cancelled?"Cancelled":result_->status==SearchStatus::Success?"Complete":"Finished with errors");if(!cancelled)progressBar_->setValue(100);
    std::vector<std::optional<double>> times(5),memory(5);QStringList summary;double fastest=std::numeric_limits<double>::infinity(),least=std::numeric_limits<double>::infinity();QString fastestName="N/A",leastName="N/A";
    auto fmt=[](std::optional<double> v,int decimals=2){return v?QString::number(*v,'f',decimals):QString("N/A");};
    for(int i=0;i<5;++i){std::vector<double> ns,mem,discovered,expanded,frontier;std::vector<const BenchmarkSample*> successful;QStringList failures;for(const auto&s:result_->samples)if(s.taskType==BenchmarkTask::Search&&s.algorithm==toString(algorithms[i])){if(s.status==SearchStatus::Success){successful.push_back(&s);if(s.elapsedNs)ns.push_back(double(*s.elapsedNs));mem.push_back(double(s.search.metrics.estimatedAuxBytes));discovered.push_back(double(s.search.metrics.discoveredStates));expanded.push_back(double(s.search.metrics.expandedStates));frontier.push_back(double(s.search.metrics.frontierPeak));}else {
            const auto detail = QString::fromStdString(s.search.message);
            auto reason = statusName(s.status);
            if (s.status == SearchStatus::ResourceLimit) {
                if (detail.contains("maxRecursionDepth", Qt::CaseInsensitive))
                    reason = "Recursion Limit";
                else if (detail.contains("timeout", Qt::CaseInsensitive))
                    reason = "Timed Out";
            }
            if (!failures.contains(reason)) failures.append(reason);
        }}
        auto t=median(ns),m=median(mem);if(t){times[i]=*t/1e6;if(*times[i]<fastest){fastest=*times[i];fastestName=algorithmNames[i];}}if(m){memory[i]=*m/1024.0;if(*memory[i]<least){least=*memory[i];leastName=algorithmNames[i];}}
        const BenchmarkSample* representative=nullptr;if(!successful.empty()){auto sorted=successful;std::sort(sorted.begin(),sorted.end(),[](auto*a,auto*b){return a->elapsedNs.value_or(0)<b->elapsedNs.value_or(0);});representative=sorted[sorted.size()/2];}
        auto fmtCount=[&](std::vector<double> v){auto x=median(std::move(v));return x?QString::number(qulonglong(std::llround(*x))):QString("N/A");};
        const auto state = failures.isEmpty()
                               ? (representative ? QString("Success") : QString("Not run"))
                               : failures.join(" / ") + (representative ? " / Success" : "");
        const auto pathLen = representative ? QString::number(representative->search.steps) : "N/A";
        const auto cost = representative ? QString::number(representative->search.totalCost) : "N/A";
        const QStringList values{algorithmNames[i], fmt(times[i]), fmt(memory[i]), fmtCount(discovered),
                                 fmtCount(expanded), fmtCount(frontier), pathLen, cost, state};
        for (int column = 0; column < values.size(); ++column) {
            resultsTable_->item(i, column)->setText(values[column]);
            resultsTable_->item(i, column)->setToolTip(values[column]);
        }
        pathStatusLabels_[i]->setText(state);
        pathLengthLabels_[i]->setText("Path Length: " + pathLen + "  |  Total Cost: " + cost);
        pathPreviews_[i]->setPath(representative ? representative->search.coordinates : std::vector<Position>{});
    }
    timeChart_->setValues(times);memoryChart_->setValues(memory);
    summary<<QString("<b>Fastest Algorithm:</b> %1 (%2 ms median).").arg(fastestName.toHtmlEscaped(),fmt(fastestName=="N/A"?std::optional<double>{}:std::optional<double>{fastest}).toHtmlEscaped());summary<<QString("<b>Lowest Memory Estimate:</b> %1 (%2 KB median auxiliary estimate).").arg(leastName.toHtmlEscaped(),fmt(leastName=="N/A"?std::optional<double>{}:std::optional<double>{least}).toHtmlEscaped());summary<<"<b>Shortest-Path Guarantee:</b> BFS guarantees shortest paths for unit-cost transitions; A* depends on an admissible/consistent heuristic and supported transition costs; DFS has no shortest-path guarantee.";
    int bestScore=-1,bestExpanded=-1,bestDiscovered=-1;QString efficient="N/A";for(int i=0;i<5;++i){std::vector<double> e,d;for(const auto&s:result_->samples)if(s.taskType==BenchmarkTask::Search&&s.algorithm==toString(algorithms[i])&&s.status==SearchStatus::Success){e.push_back(s.search.metrics.expandedStates);d.push_back(s.search.metrics.discoveredStates);}auto em=median(e),dm=median(d);if(em&&dm){int score=int(*em+*dm);if(bestScore<0||score<bestScore){bestScore=score;bestExpanded=int(*em);bestDiscovered=int(*dm);efficient=algorithmNames[i];}}}summary<<QString("<b>Search Efficiency:</b> %1 had the lowest combined median discovered/expanded count (%2/%3); frontier peaks are shown in the table.").arg(efficient.toHtmlEscaped()).arg(bestDiscovered<0?0:bestDiscovered).arg(bestExpanded<0?0:bestExpanded);QString html="<div style='line-height:145%'>";for(const auto& line:summary)html+="<p style='margin:4px 0'>"+line+"</p>";html+="</div>";summaryLabel_->setText(html);
}
