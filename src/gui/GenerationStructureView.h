#pragma once
#include "gui/GenerationReplayState.h"
#include <QWidget>
#include <vector>
class GenerationStructureView final : public QWidget {
    Q_OBJECT
  public:
    explicit GenerationStructureView(bool prim, QWidget* parent = nullptr);
    void setFrame(const mazelab::GenerationReplayState*, const mazelab::StepEvent*,
                  bool incomplete = false);
    // Accessibility and UI checks use the same real labels that are painted on the nodes.
    QString operation() const {
        return operation_;
    }
    std::vector<std::size_t> displayedDsuNodes() const {
        return nodes_;
    }
    std::vector<std::uint64_t> displayedHeapEntries() const;

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    const mazelab::GenerationReplayState* state_ = nullptr;
    const mazelab::StepEvent* event_ = nullptr;
    bool prim_ = false, incomplete_ = false;
    QString operation_;
    std::vector<std::size_t> nodes_;
};
