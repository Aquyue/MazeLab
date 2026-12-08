#pragma once
#include "app/MazeWorkflow.h"
#include <QWidget>
#include <memory>
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QThread;
class GenerationPreviewWidget;

class MazeSetup final : public QWidget {
    Q_OBJECT
  public:
    explicit MazeSetup(QWidget* parent = nullptr);
    ~MazeSetup() override;
    void open(bool canCancel);
  signals:
    void dismissed();
    void accepted(const mazelab::Maze& maze);
  private:
    void generate();
    void updateDimensions();
    void setBusy(bool busy);
    void finish();
    void showForm();
    void dismiss();
    struct FormValues {
        bool layered, mechanics;
        int rows, cols, generator;
        QString seed;
    };
    FormValues openedWith_{};
    QWidget *form_, *previewPage_;
    QStackedWidget* pages_;
    QPushButton *type2D_, *type3D_, *generate_, *cancel_;
    QSpinBox *rows_, *cols_;
    QComboBox* generator_;
    QLineEdit* seed_;
    QCheckBox* mechanics_;
    QLabel *details_, *status_;
    GenerationPreviewWidget* preview_;
    QThread* worker_ = nullptr;
    std::shared_ptr<mazelab::RunControl> control_;
    std::optional<mazelab::Maze> ready_;
    bool canCancel_ = false;
    bool abandon_ = false;
};
