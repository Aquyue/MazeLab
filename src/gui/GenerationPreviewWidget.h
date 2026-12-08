#pragma once
#include "gui/GenerationReplayState.h"
#include <QWidget>
#include <functional>
class QLabel;
class QPlainTextEdit;
class QRadioButton;
class QPushButton;
class QComboBox;
class QSlider;
class QTimer;
class GenerationCanvas;
class GenerationStructureView;
class GenerationFlowLayout;
class QDialog;
class GenerationPreviewWidget final : public QWidget {
    Q_OBJECT
  public:
    explicit GenerationPreviewWidget(QWidget* parent = nullptr);
    void setSingleTrack(int side);
    void enableAdoption(std::function<void(int)> handler);
    void setAdoptionEnabled(bool enabled);
    void suspend();
    void setFooterActions(QWidget* cancel, QWidget* use);
    void load(std::shared_ptr<const mazelab::GenerationPreview>);
    void invalidate();
    void select(int side);
    int selected() const {
        return selected_;
    }
    bool playing() const;
    void pause();
    void play();
    void step();
    void reset();
    void seek(int value);
    void skipToEnd();
    const mazelab::GenerationTimeline& timeline() const {
        return timeline_;
    }
    std::function<void(int)> selectionChanged;

  private:
    void resizeEvent(QResizeEvent*) override;
    bool eventFilter(QObject*, QEvent*) override;
    void refresh();
    void showDetails(int side, bool visible);
    void advance();
    mazelab::GenerationTimeline timeline_;
    GenerationCanvas* maps_[2];
    QWidget* panels_[2];
    QRadioButton* radios_[2];
    QLabel* meta_[2];
    QLabel* actions_[2];
    QPlainTextEdit* structures_[2];
    GenerationStructureView* graphs_[2];
    QDialog* details_[2];
    QPushButton* detailButtons_[2];
    QPushButton* adopt_[2]{};
    QWidget* controlsHost_;
    GenerationFlowLayout* controlsLayout_;
    QPushButton *play_, *step_, *reset_, *skip_;
    QComboBox* mode_;
    QSlider *slider_, *speed_;
    QLabel* progress_;
    QTimer* timer_;
    bool singleStep_ = false, finalOnly_ = false;
    int selected_ = 0, singleTrack_ = -1;
    bool adoptionEnabled_ = true;
};
