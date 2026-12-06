#include "gui/GameTheme.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QWidget>
#include <QDebug>
#include <QtGlobal>
#include <algorithm>

namespace {
QString bodyFamily;
QString titleFamily;
}

void GameTheme::apply(QWidget* root) {
    const int fontId = QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/PixelifySans-VariableFont_wght.ttf"));
    QString pixelFamily;
    if (fontId >= 0) {
        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (!families.isEmpty()) pixelFamily = families.constFirst();
    }
    if (pixelFamily.isEmpty()) qWarning() << "Unable to register bundled Pixelify Sans; using system title font.";
    const QStringList installed = QFontDatabase().families();
    QString body = "Segoe UI";
    if (!installed.contains(body)) body = QApplication::font().family();
    QString title = pixelFamily.isEmpty() ? (installed.contains("Georgia") ? "Georgia" : body) : pixelFamily;
    QFont appFont(body, 10);
    appFont.setStyleStrategy(QFont::PreferAntialias);
    QApplication::setFont(appFont);
    bodyFamily = body;
    titleFamily = title;
    root->setStyleSheet(QString::fromUtf8(R"QSS(
QMainWindow, QWidget { background-color:#171b22; color:#e8dfcb; font-family:"%1"; }
QFrame#leftpanel, QFrame#rightpanel, QFrame#mazepanel, QFrame#algorithmPanel, QGroupBox { background:#252a32; border:1px solid #625b4c; border-radius:5px; }
QGroupBox { margin-top:17px; padding:16px 8px 7px; color:#e0ba68; font-family:"%2"; font-weight:700; border:1px solid #756443; }
QGroupBox::title { subcontrol-origin:margin; left:10px; padding:0 5px; }
QLabel { background:transparent; color:#e1d8c7; }
QLabel#textlabel { color:#e3bf70; font-family:"%2"; font-weight:700; padding:8px 2px; }
QLabel#playerStatusLabel, QLabel#inventoryLabel, QLabel#label { color:#dfba68; font-family:"%2"; font-weight:700; }
QLabel#stepsLabel, QLabel#costLabel { color:#f0d58c; font-weight:700; padding:2px; }
QPushButton { color:#eee5d3; background:#343942; border:1px solid #81734f; border-radius:4px; padding:7px 10px; min-height:20px; font-weight:600; }
QPushButton:hover { background:#464538; border-color:#d0ad5c; color:#ffe3a0; }
QPushButton:pressed { background:#20242a; border-color:#b78b3c; padding-top:8px; }
QPushButton:disabled { color:#77756f; background:#292c31; border-color:#45464a; }
QPushButton#generateMazeButton, QPushButton#autoPlayButton { background:#51452f; border-color:#b18b48; color:#ffe1a0; }
QComboBox, QSpinBox, QLineEdit { color:#f0e8d8; background:#1c2027; border:1px solid #696354; border-radius:3px; padding:5px 7px; min-height:20px; selection-background-color:#816638; }
QComboBox:hover, QSpinBox:hover, QLineEdit:hover { border-color:#c4a45e; }
QComboBox QAbstractItemView { background:#252a32; color:#eee5d3; selection-background-color:#5b4d33; }
QCheckBox { spacing:7px; }
QCheckBox::indicator { width:15px; height:15px; }
QCheckBox::indicator:unchecked { background:#1c2027; border:1px solid #81734f; }
QCheckBox::indicator:checked { background:#b18b48; border:1px solid #e0c477; }
QStatusBar { background:#11151b; color:#c9bea8; border-top:1px solid #625b4c; }
QWidget#portalSlot { background:#1b2027; border:1px solid #78633b; border-radius:4px; }
QLabel#portalSlot { background:transparent; border:0; padding:4px; color:#f0d58c; }
)QSS").arg(body, title));
    updateScale(root);
}

void GameTheme::updateScale(QWidget* root) {
    if (!root || bodyFamily.isEmpty()) return;
    const qreal scale = qBound<qreal>(0.90, qMin(root->width() / 1280.0, root->height() / 720.0), 1.20);
    const auto setFont = [scale](QWidget* widget, qreal base, const QString& family) {
        QFont font(family);
        font.setPointSizeF(qBound<qreal>(9.0, base * scale, base >= 20.0 ? base : 18.0));
        font.setStyleStrategy(QFont::PreferAntialias);
        widget->setFont(font);
    };
    const auto labels = root->findChildren<QWidget*>();
    for (QWidget* widget : labels) {
        qreal base = 10.0;
        if (widget->objectName() == "textlabel") base = 36.0;
        else if (widget->objectName() == "label") base = 21.0;
        else if (widget->objectName() == "groupBoxplayerStatusGroupBox" || widget->objectName() == "inventoryGroupBox") base = 22.0;
        else if (widget->inherits("QGroupBox")) base = 15.0;
        else if (widget->objectName() == "stepsLabel" || widget->objectName() == "costLabel") base = 11.0;
        const bool titleWidget = widget->objectName() == "textlabel" || widget->objectName() == "label" || widget->inherits("QGroupBox");
        setFont(widget, base, titleWidget ? titleFamily : bodyFamily);
    }
    QFont font(bodyFamily);
    font.setPointSizeF(10.0 * scale);
    QApplication::setFont(font);
    root->setFont(font);
}
