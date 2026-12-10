#include "gui/GameTheme.h"
#include <QApplication>
#include <QFontDatabase>
#include <QWidget>
#include <QFileInfo>
QString GameTheme::pixelFontFamily() {
    static QString pixel;
    if (pixel.isEmpty()) {
        const int id =
            QFontDatabase::addApplicationFont(":/fonts/PixelifySans-VariableFont_wght.ttf");
        const auto families = QFontDatabase::applicationFontFamilies(id);
        pixel = families.isEmpty() ? "Consolas" : families.first();
    }
    return pixel;
}
void GameTheme::apply(QWidget* root) {
    const auto pixel = pixelFontFamily();
    // The offscreen platform may not enumerate Windows fonts. Use the installed
    // body font there too, so test renders match the native Windows UI.
#ifdef Q_OS_WIN
    if (!QFontDatabase::families().contains("Segoe UI")) {
        const auto path = qEnvironmentVariable("WINDIR") + "/Fonts/segoeui.ttf";
        if (QFileInfo::exists(path))
            QFontDatabase::addApplicationFont(path);
    }
#endif
    QApplication::setFont(QFont("Segoe UI", 12));
    root->setStyleSheet(QString::fromUtf8(R"QSS(
QWidget { color:#D5D9E2; font-family:"Segoe UI"; font-size:12pt; }
QWidget#sideContents { background:#242833; }
QMainWindow, QDialog, QWidget#centralWidget { background:#171b22; }
QFrame[panel="true"] { background:#242833; border:1px solid #766B4A; border-radius:5px; }
QWidget#header, QWidget#toolbar, QWidget#playbar { background:#1c222b; border:1px solid #464849; border-radius:4px; }
QLabel { background:transparent; border:0; }
QFrame[metric="true"] { background:#1B2430; border:1px solid #766B4A; border-radius:4px; }
QWidget[generationPanel="true"] { background:#242833; }
QPlainTextEdit#kruskalDsu, QPlainTextEdit#primHeap { background-color:#FFFFFF; color:#242833; }
QTableWidget { background:#1B2430; alternate-background-color:#242833; color:#D5D9E2; gridline-color:#454D5A; selection-background-color:#51432B; selection-color:#FFFFFF; }
QTableWidget::item { color:#D5D9E2; padding:4px 6px; }
QHeaderView::section { background:#29313D; color:#E2E5EB; border:1px solid #454D5A; padding:6px 5px; font-weight:600; }
QLabel[entry="true"] { border:1px solid #78694b; border-radius:4px; padding:3px 5px; background:#1c232c; }
QLabel[role="title"] { font-family:"%1"; color:#EBC66F; font-weight:600; font-size:17pt; }
QLabel[role="labHeading"] { font-family:"%1"; color:#EBC66F; font-weight:600; font-size:18pt; }
QLabel[role="queueTitle"] { font-family:"%1"; color:#EBC66F; font-weight:600; font-size:16pt; }
QLabel[role="pageTitle"], QLabel[role="logo"] { font-family:"%1"; color:#EBC66F; font-weight:600; font-size:22pt; }
QLabel[role="value"] { color:#ecc775; font-weight:600; font-size:20pt; }
QLabel[role="metricLabel"] { color:#D5D9E2; font-size:14pt; }
QLabel[role="inventoryText"] { color:#D5D9E2; font-size:14pt; }
QLabel[role="inspectorNote"] { color:#ddcfa7; font-size:12pt; }
QLabel[role="muted"] { color:#9AA8B8; font-size:10pt; }
QLabel#statusBadge { color:#edce80; background:#51432b; padding:5px 10px; border:1px solid #95743e; border-radius:3px; }
QPushButton, QToolButton { background:#2b323c; border:1px solid #8c794e; border-radius:4px; color:#eee8da; padding:8px 13px; min-height:22px; font-size:12pt; font-weight:600; }
QPushButton:hover, QToolButton:hover { background:#3b4146; border-color:#e3bd66; }
QPushButton:pressed, QToolButton:pressed { background:#171d24; }
QPushButton:disabled, QToolButton:disabled { color:#777e88; background:#2a3039; border-color:#494e57; }
QPushButton[primary="true"] { background:#bb934b; color:#171b22; border-color:#ebc574; }
QPushButton[primary="true"]:hover { background:#d1ac60; }
QPushButton[primary="true"]:disabled { background:#343b44; color:#7c8490; border-color:#535961; }
QPushButton#restartButton, QPushButton#hintButton { font-size:16pt; min-height:34px; }
QPushButton[nav="true"] { background:transparent; border:0; border-bottom:3px solid transparent; border-radius:0; color:#d0d4dc; font-size:14pt; padding:9px 22px; }
QWidget#setupCanvas, QWidget#generationMapsContent { background:#171b22; }
QPushButton[mapCard="true"] { background:#1c232d; border:2px solid #635944; min-height:220px; padding:0; }
QPushButton[mapCard="true"]:checked { background:#29303b; border-color:#e9c36e; }
QPushButton[sectionTab="true"]:checked { background:#695434; border-color:#e9c36e; color:#ffdf94; }
QLabel[role="generationAlgorithm"] { font-family:"%1"; color:#EBC66F; font-size:17pt; font-weight:600; }
QLabel[role="generationModule"] { color:#9AA8B8; }
QPushButton[nav="true"]:checked { border-bottom:3px solid #e9c36e; color:#edca78; }
QComboBox, QLineEdit, QSpinBox { background:#171d25; border:1px solid #84744f; border-radius:3px; padding:6px 9px; min-height:26px; color:#ebe5d7; font-size:12pt; }
QComboBox QAbstractItemView { background:#252c36; color:#eee8dd; selection-background-color:#6e5833; }
QCheckBox { spacing:8px; padding:3px; }
QCheckBox::indicator { width:16px; height:16px; border:1px solid #a0854c; background:#171d25; }
QCheckBox::indicator:checked { background:#d0a953; }
QGroupBox { border:1px solid #665c47; border-radius:4px; margin-top:14px; padding:15px 10px 8px; color:#e4bf6b; }
QGroupBox::title { subcontrol-origin:margin; left:10px; padding:0 5px; }
QSlider::groove:horizontal { height:5px; background:#505965; border-radius:2px; }
QSlider::sub-page:horizontal { background:#d9b564; border-radius:2px; }
QSlider::handle:horizontal { width:15px; margin:-5px 0; border:1px solid #be9750; background:#edce86; border-radius:7px; }
QMenu { background:#252c35; border:1px solid #8f784a; padding:5px; }
QMenu::item { padding:8px 22px; }
QMenu::item:selected { background:#5d4d30; }
QStatusBar { color:#aab2bf; background:#13181e; border-top:1px solid #3f454e; font-size:10pt; }
QScrollArea { background:transparent; border:0; }
QScrollBar:vertical, QScrollBar:horizontal { background:#171b22; border:0; }
QScrollBar:vertical { width:11px; }
QScrollBar:horizontal { height:11px; }
QScrollBar::handle { background:#59616e; border:1px solid #171b22; border-radius:4px; }
QScrollBar::handle:vertical { min-height:26px; }
QScrollBar::handle:horizontal { min-width:26px; }
QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
QToolTip { background:#303641; color:#f1dfb8; border:1px solid #a88a4c; padding:5px; }
)QSS")
                            .arg(pixel));
}
void GameTheme::updateScale(
    QWidget*) { /* Layouts and Qt's device-independent scaling handle resizing. */ }
