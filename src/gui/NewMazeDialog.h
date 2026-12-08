#pragma once
#include "gui/GenerationReplayState.h"
#include "common/RunControl.h"
#include <QDialog>
#include <memory>
class QComboBox;
class QSpinBox;
class QCheckBox;
class QLineEdit;
class QPushButton;
class QLabel;
class QTimer;
class QThread;
class QFrame;
class QToolButton;
class GenerationPreviewWidget;
class NewMazeDialog : public QDialog {
    Q_OBJECT
  public:
    explicit NewMazeDialog(QWidget* parent = nullptr, bool comparisonOnly = false,
                           mazelab::RunLimits limits = {}, bool embedded = false);
    ~NewMazeDialog() override;
    mazelab::GenerateConfig config() const;
    bool includeMechanics() const;
    bool previewReady() const;
    const mazelab::GenerateResult* selectedResult() const;
    std::shared_ptr<const mazelab::GenerationPreview> previewBatch() const {
        return batch_;
    }
    std::uint64_t requestRevision() const {
        return revision_;
    }
    void configureComparison(const mazelab::Maze& maze);
    void setAdoptionEnabled(bool enabled);
    void suspendPreview();
  signals:
    void mazeChosen(const mazelab::GenerateConfig&, bool mechanics, mazelab::GenerateResult);
  public:
    void done(int result) override;

  private:
    void resizeEvent(QResizeEvent*) override;
    void updateSummary();
    void showSettings();
    void syncPreset();
    void invalidate();
    void prepare();
    void refreshUse();
    void validateAndAccept();
    QComboBox *difficulty_, *comparison_;
    QSpinBox *rows_, *cols_;
    QCheckBox* mechanics_;
    QLineEdit* seed_;
    QPushButton* use_;
    QLabel* status_;
    QLabel *summary_, *seedSummary_;
    QFrame* settingsPanel_;
    QToolButton *settingsButton_, *inputModeButton_;
    GenerationPreviewWidget* preview_;
    QTimer* debounce_;
    QThread* worker_ = nullptr;
    mazelab::RunLimits limits_;
    std::shared_ptr<std::atomic_bool> cancellation_;
    std::shared_ptr<const mazelab::GenerationPreview> batch_;
    std::uint64_t revision_ = 0;
    std::uint32_t resolvedSeed_ = 0;
    bool current_ = false, closing_ = false;
    bool embedded_ = false;
};
