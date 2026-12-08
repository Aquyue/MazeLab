#pragma once
#include "gui/NewMazeDialog.h"
// The legacy Compare entry uses exactly the New Maze generation/replay components.
class GenerationComparePanel final : public NewMazeDialog {
    Q_OBJECT
  public:
    explicit GenerationComparePanel(QWidget* parent = nullptr, bool embedded = false);
};
