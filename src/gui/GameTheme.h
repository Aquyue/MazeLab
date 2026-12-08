#pragma once
#include <QString>

class QWidget;

namespace GameTheme {
QString pixelFontFamily();
void apply(QWidget* root);
void updateScale(QWidget* root);
}
