#pragma once
#include "common/Maze.h"
#include "common/RunControl.h"
#include "lab/BenchmarkRunner.h"
#include <QDialog>
#include <QPointer>
#include <optional>
#include <memory>
#include <vector>

class QLabel;
class QPushButton;
class QProgressBar;
class QThread;
class QTableWidget;
class QString;
class AlgorithmPathPreview;
class PerformanceBarChart;

class AlgorithmComparePanel final : public QDialog {
    Q_OBJECT
  public:
    explicit AlgorithmComparePanel(std::optional<mazelab::Maze> maze, QWidget* parent = nullptr,
                                   std::optional<mazelab::SearchState> initialState = std::nullopt,
                                   bool embedded = false);
    ~AlgorithmComparePanel() override;
    void reject() override;
  private:
    void startComparison();
    void applyResult(mazelab::BenchmarkResult result);
    void updateProgress(std::size_t completed, std::size_t total, bool warmup,
                        const QString& algorithm);
    void setBusy(bool busy);
    std::optional<mazelab::Maze> maze_;
    std::optional<mazelab::SearchState> initialState_;
    QPushButton *runButton_ = nullptr, *stopButton_ = nullptr, *exportButton_ = nullptr;
    QLabel *progressLabel_ = nullptr, *tableStatus_ = nullptr, *summaryLabel_ = nullptr;
    QProgressBar* progressBar_ = nullptr;
    QTableWidget* resultsTable_ = nullptr;
    std::vector<QLabel*> pathLengthLabels_, pathStatusLabels_;
    std::vector<AlgorithmPathPreview*> pathPreviews_;
    PerformanceBarChart *timeChart_ = nullptr, *memoryChart_ = nullptr;
    QThread* worker_ = nullptr;
    std::shared_ptr<mazelab::RunControl> control_;
    std::optional<mazelab::BenchmarkResult> result_;
};
