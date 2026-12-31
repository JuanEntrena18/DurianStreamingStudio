/******************************************************************************
    Durian Streaming Studio — Shared Native Qt 6 UI Kit (SVG Icons, Fonts, Toast)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "durian-ui-kit.hpp"

#include <QFontDatabase>
#include <QPainter>
#include <QPixmap>
#include <QStyle>
#include <QSvgRenderer>
#include <QWidget>

namespace durian::ui {

QString consoleBaseStyleSheet()
{
	// Durian Nocturne Brass — Unique Broadcast Console Design System (Hallmark)
	// Obsidian Ink #0C0E13 · Elevated Slate #13161F · Surface #191D29 · Hairline #262C3D
	// Warm Ivory #F3EFE6 · Pewter #8F98AC · Burnished Amber #E8B93C · Jade #27C281 · Coral #F04E4E
	return QStringLiteral(
		// Core surfaces & structural strips
		"QWidget[durianRoot='true'] { background: #0C0E13; color: #F3EFE6; }"
		"QWidget#durianHeader { background: #13161F; border-bottom: 1px solid #262C3D; }"
		"QWidget#durianFooter { background: #13161F; border-top: 1px solid #262C3D; }"
		"QFrame#durianDivider { background: #262C3D; max-height: 1px; min-height: 1px; border: none; }"
		"QFrame#durianStrip { background: #13161F; border: 1px solid #262C3D; border-radius: 6px; }"
		"QFrame#modCard { background: #161A24; border: 1px solid #282F42; border-radius: 6px; }"
		"QFrame#durianStripLive { background: #1F1417; border: 1px solid #F04E4E; border-radius: 6px; }"
		"QFrame#durianStripOk { background: #121E1A; border: 1px solid #27C281; border-radius: 6px; }"
		// Typography (warm ivory hierarchy, sentence case)
		"QLabel#dockTitle { color: #F3EFE6; font-size: 13px; font-weight: 700; }"
		"QLabel#secTitle { color: #9DA6BA; font-size: 11px; font-weight: 600; padding-top: 2px; }"
		"QLabel#mutedText { color: #8F98AC; font-size: 11px; }"
		"QLabel#dimLabel { color: #8F98AC; font-size: 11px; }"
		"QLabel#errText { color: #FCA5A5; font-size: 11px; font-weight: 600; }"
		"QLabel#emptyState { color: #8F98AC; font-size: 12px; padding: 22px 14px; }"
		"QLabel#monoCount { background: #191D29; color: #F3EFE6; border: 1px solid #282F42; "
		"  border-radius: 4px; padding: 1px 6px; font-size: 11px; font-weight: 700; }"
		// Semantic status pills
		"QLabel#pillIdle { background: #191D29; color: #8F98AC; border: 1px solid #282F42; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 600; }"
		"QLabel#pillLive { background: #F04E4E; color: #FFFFFF; border: 1px solid #F04E4E; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		"QLabel#pillOk { background: rgba(39,194,129,30); color: #5BE3A8; border: 1px solid #27C281; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		"QLabel#pillWarn { background: rgba(232,185,60,28); color: #F5CF6B; border: 1px solid #E8B93C; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		"QLabel#pillInfo { background: rgba(76,168,245,28); color: #86C8FA; border: 1px solid #4CA8F5; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		// Inputs & text areas (crisp instant focus ring)
		"QLineEdit, QComboBox, QSpinBox, QPlainTextEdit, QTextEdit { background: #161A24; color: #F3EFE6; "
		"  border: 1px solid #282F42; border-radius: 5px; padding: 6px 9px; font-size: 12px; min-width: 0px; }"
		"QLineEdit:hover, QComboBox:hover, QSpinBox:hover, QPlainTextEdit:hover { border-color: #3E4761; }"
		"QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QPlainTextEdit:focus, QTextEdit:focus { "
		"  border-color: #E8B93C; background: #11141C; }"
		"QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled { color: #5A6275; background: #11141C; }"
		"QComboBox::drop-down { border: none; width: 20px; }"
		"QComboBox QAbstractItemView { background: #161A24; color: #F3EFE6; border: 1px solid #2E364D; "
		"  selection-background-color: rgba(232,185,60,42); selection-color: #FFFFFF; outline: none; }"
		"QCheckBox { color: #CDD2DF; font-size: 12px; spacing: 7px; }"
		"QCheckBox::indicator { width: 15px; height: 15px; border-radius: 4px; border: 1px solid #3A435C; background: #161A24; }"
		"QCheckBox::indicator:checked { background: #E8B93C; border-color: #F4CA59; }"
		// Tactile console buttons
		"QPushButton { background: #191D29; color: #F3EFE6; border: 1px solid #2C3347; "
		"  border-radius: 5px; padding: 6px 10px; font-size: 12px; font-weight: 600; min-width: 0px; }"
		"QPushButton:hover { background: #222838; border-color: #4A5470; color: #FFFFFF; }"
		"QPushButton:focus { border-color: #E8B93C; }"
		"QPushButton:pressed { background: #12151E; }"
		"QPushButton:checked { background: rgba(232,185,60,28); border-color: #E8B93C; color: #FAE29C; }"
		"QPushButton:disabled { background: #12151E; border-color: #1F2433; color: #545C70; }"
		// Primary action (Durian Burnished Amber-Brass)
		"QPushButton#btnAccent { background: #E8B93C; border: 1px solid #F4CA59; color: #0C0E13; font-weight: 700; }"
		"QPushButton#btnAccent:hover { background: #F4CA59; color: #0C0E13; }"
		"QPushButton#btnAccent:disabled { background: #242938; border-color: #242938; color: #5A6275; }"
		// Semantic broadcast switches
		"QPushButton#btnStart { background: #132A22; border: 1px solid #27C281; color: #CCF7E4; font-weight: 700; }"
		"QPushButton#btnStart:hover { background: #1A3A2E; color: #FFFFFF; }"
		"QPushButton#btnDanger { background: #381519; border: 1px solid #F04E4E; color: #FFD8D9; font-weight: 700; }"
		"QPushButton#btnDanger:hover { background: #4D1D23; color: #FFFFFF; }"
		"QPushButton#btnDangerSolid { background: #CF383D; border: 1px solid #F04E4E; color: #FFFFFF; font-weight: 700; }"
		"QPushButton#btnDangerSolid:hover { background: #E34449; }"
		"QPushButton#btnInfo { background: #15253A; border: 1px solid #4CA8F5; color: #D6ECFF; font-weight: 600; }"
		"QPushButton#btnInfo:hover { background: #1D3452; color: #FFFFFF; }"
		"QPushButton#btnQuiet { background: transparent; border: 1px solid transparent; color: #8F98AC; padding: 4px 7px; font-size: 11px; }"
		"QPushButton#btnQuiet:hover { background: #1E2332; border-color: #2C3347; color: #F3EFE6; }"
		"QPushButton#btnQuiet:checked { background: rgba(232,185,60,26); border-color: #E8B93C; color: #FAE29C; }"
		// Segmented filter tabs
		"QPushButton#segBtn { background: #161A24; color: #8F98AC; border: 1px solid #262C3D; "
		"  border-radius: 5px; padding: 4px 7px; font-size: 11px; font-weight: 600; }"
		"QPushButton#segBtn:hover { color: #F3EFE6; border-color: #3E4761; }"
		"QPushButton#segBtn:checked { background: #222838; color: #F3EFE6; border-color: #E8B93C; }"
		// Sliders (tactile broadcast faders)
		"QSlider::groove:horizontal { height: 5px; background: #232838; border-radius: 3px; }"
		"QSlider::sub-page:horizontal { background: #E8B93C; border-radius: 3px; }"
		"QSlider::handle:horizontal { width: 13px; height: 13px; margin: -4px 0; border-radius: 7px; "
		"  background: #F3EFE6; border: 2px solid #E8B93C; }"
		// Lists & Tabs
		"QListView, QListWidget { background: #0C0E13; border: none; outline: none; }"
		"QListWidget#panelList { background: #12151E; border: 1px solid #262C3D; border-radius: 6px; padding: 4px; }"
		"QListWidget#panelList::item { padding: 6px 8px; border-radius: 4px; color: #F3EFE6; font-size: 12px; }"
		"QListWidget#panelList::item:hover { background: #1C2130; }"
		"QListWidget#panelList::item:selected { background: rgba(232,185,60,34); color: #FFFFFF; }"
		"QTabWidget::pane { border: none; background: #0C0E13; }"
		"QTabBar::tab { background: transparent; color: #8F98AC; border: none; border-bottom: 2px solid transparent; "
		"  padding: 7px 11px; font-size: 12px; font-weight: 600; }"
		"QTabBar::tab:hover { color: #F3EFE6; }"
		"QTabBar::tab:selected { color: #F3EFE6; border-bottom: 2px solid #E8B93C; }"
		// Precision slim scrollbars for narrow responsive docks
		"QScrollArea { background: transparent; border: none; }"
		"QScrollBar:vertical { background: transparent; width: 6px; margin: 2px 0; }"
		"QScrollBar::handle:vertical { background: #2B3246; border-radius: 3px; min-height: 24px; }"
		"QScrollBar::handle:vertical:hover { background: #E8B93C; }"
		"QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
		"QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"
		"QScrollBar:horizontal { background: transparent; height: 6px; margin: 0 2px; }"
		"QScrollBar::handle:horizontal { background: #2B3246; border-radius: 3px; min-width: 24px; }"
		"QScrollBar::handle:horizontal:hover { background: #E8B93C; }"
		"QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }");
}

void setWidgetRole(QWidget *w, const QString &objectName)
{
	if (!w || w->objectName() == objectName) {
		return;
	}
	w->setObjectName(objectName);
	w->style()->unpolish(w);
	w->style()->polish(w);
}

QFont uiFont(int pointSize, QFont::Weight weight)
{
	QFont f = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
	f.setPointSize(pointSize);
	f.setWeight(weight);
	return f;
}

QFont monoFont(int pointSize, QFont::Weight weight)
{
	QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
	f.setPointSize(pointSize);
	f.setWeight(weight);
	return f;
}

QIcon svgIcon(const char *svgPathData, const QColor &color, int sizePx)
{
	const QString hex = color.name(QColor::HexRgb);
	QString xml = QStringLiteral(
			      "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' color='%1'>%2</svg>")
			      .arg(hex, QString::fromUtf8(svgPathData));
	xml.replace(QStringLiteral("currentColor"), hex);

	// Render at 2x for crisp HiDPI scaling
	const int px = sizePx * 2;
	QPixmap pix(px, px);
	pix.fill(Qt::transparent);
	pix.setDevicePixelRatio(2.0);

	QSvgRenderer renderer(xml.toUtf8());
	QPainter p(&pix);
	p.setRenderHint(QPainter::Antialiasing, true);
	renderer.render(&p, QRectF(0, 0, sizePx, sizePx));
	p.end();

	return QIcon(pix);
}

DurianToast::DurianToast(QWidget *parent) : QLabel(parent)
{
	setAlignment(Qt::AlignCenter);
	setWordWrap(true);
	hide();

	m_timer = new QTimer(this);
	m_timer->setSingleShot(true);
	connect(m_timer, &QTimer::timeout, this, &QWidget::hide);
}

void DurianToast::showMessage(const QString &msg, bool isAlert, int durationMs)
{
	setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 6px 10px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 6px 10px; font-size: 11px; font-weight: 600;");
	setText(msg);
	show();
	m_timer->start(durationMs);
}

} // namespace durian::ui
