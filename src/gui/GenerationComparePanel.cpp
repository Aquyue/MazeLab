#include "gui/GenerationComparePanel.h"
GenerationComparePanel::GenerationComparePanel(QWidget* parent, bool embedded)
    : NewMazeDialog(parent, true, {}, embedded) {
    setObjectName("generationCompareDialog");
}
