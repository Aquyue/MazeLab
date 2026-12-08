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
    QApplication::setFont(QFont("Segoe UI", 10));
    root->setStyleSheet(QString::fromUtf8(R"QSS(
QWidget { color:#e7e4db; font-family:"Segoe UI"; font-size:13px; }
QWidget#sideContents { background:#222831; }
QMainWindow, QDialog, QWidget#centralWidget { background:#171b22; }
QFrame[panel="true"] { background:#222831; border:1px solid #766442; border-radius:5px; }
QWidget#header, QWidget#toolbar, QWidget#playbar { background:#1c222b; border:1px solid #464849; border-radius:4px; }
QLabel { background:transparent; border:0; }
QFrame[metric="true"] { background:#1b222b; border:1px solid #675c44; border-radius:4px; }
QLabel[entry="true"] { border:1px solid #78694b; border-radius:4px; padding:3px 5px; background:#1c232c; }
QLabel[role="title"], QLabel[role="logo"] { font-family:"%1"; color:#e5c16e; font-weight:600; font-size:22px; }
QLabel[role="logo"] { font-size:29px; }
QLabel[role="value"] { color:#ecc775; font-weight:600; font-size:25px; }
QLabel[role="muted"] { color:#a6adba; font-size:12px; }
QLabel#statusBadge { color:#edce80; background:#51432b; padding:5px 10px; border:1px solid #95743e; border-radius:3px; }
QPushButton, QToolButton { background:#2b323c; border:1px solid #8c794e; border-radius:4px; color:#eee8da; padding:8px 13px; min-height:18px; font-weight:600; }
QPushButton:hover, QToolButton:hover { background:#3b4146; border-color:#e3bd66; }
QPushButton:pressed, QToolButton:pressed { background:#171d24; }
QPushButton:disabled, QToolButton:disabled { color:#777e88; background:#2a3039; border-color:#494e57; }
QPushButton[primary="true"] { background:#bb934b; color:#171b22; border-color:#ebc574; }
QPushButton[primary="true"]:hover { background:#d1ac60; }
QPushButton[primary="true"]:disabled { background:#343b44; color:#7c8490; border-color:#535961; }
QPushButton[nav="true"] { background:transparent; border:0; border-bottom:3px solid transparent; border-radius:0; color:#d0d4dc; font-size:18px; padding:9px 22px; }
QPushButton[nav="true"]:checked { border-bottom:3px solid #e9c36e; color:#edca78; }
QComboBox, QLineEdit, QSpinBox { background:#171d25; border:1px solid #84744f; border-radius:3px; padding:6px 9px; min-height:20px; color:#ebe5d7; }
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
QStatusBar { color:#aab2bf; background:#13181e; border-top:1px solid #3f454e; font-size:12px; }
QScrollArea { background:transparent; border:0; }
QToolTip { background:#303641; color:#f1dfb8; border:1px solid #a88a4c; padding:5px; }
)QSS")
                            .arg(pixel));
}
void GameTheme::updateScale(
    QWidget*) { /* Layouts and Qt's device-independent scaling handle resizing. */ }
