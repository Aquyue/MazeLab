#ifndef GENERATIONCOMPAREPANEL_H
#define GENERATIONCOMPAREPANEL_H

#include <QDialog>
#include <memory>
#include "common/RunControl.h"
#include "generation/GenerationTypes.h"

class MazeView;
class QThread;

namespace Ui {
class GenerationComparePanel;
}

class GenerationComparePanel : public QDialog {
    Q_OBJECT

  public:
    explicit GenerationComparePanel(QWidget* parent = nullptr);
    ~GenerationComparePanel();

  private slots:
    void startComparison();
    void finishComparison();

  private:
    void closeEvent(QCloseEvent* event) override;
    void showComparison(const mazelab::GenerationComparison& comparison);

  private:
    Ui::GenerationComparePanel* ui;
    MazeView* kruskalView_ = nullptr;
    MazeView* primView_ = nullptr;
    QThread* worker_ = nullptr;
    std::shared_ptr<mazelab::RunControl> control_;
    std::optional<mazelab::GenerationComparison> result_;
};

#endif // GENERATIONCOMPAREPANEL_H
