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
	return QStringLiteral(
		// Core surface & typography
		"QWidget[durianRoot='true'] { background: #111216; color: #ECEEF2; }"
		"QWidget#durianHeader { background: #181A20; border-bottom: 1px solid #262933; }"
		"QWidget#durianFooter { background: #181A20; border-top: 1px solid #262933; }"
		"QFrame#durianDivider { background: #262933; max-height: 1px; min-height: 1px; border: none; }"
		"QFrame#durianStrip { background: #181A20; border: 1px solid #262933; border-radius: 6px; }"
		"QFrame#durianStripLive { background: #1E1719; border: 1px solid #E5484D; border-radius: 6px; }"
		"QFrame#durianStripOk { background: #151F1C; border: 1px solid #2EB67D; border-radius: 6px; }"
		// Typography (sentence case, quiet hierarchy)
		"QLabel#dockTitle { color: #ECEEF2; font-size: 13px; font-weight: 600; }"
		"QLabel#secTitle { color: #8E94A3; font-size: 11px; font-weight: 600; padding-top: 2px; }"
		"QLabel#mutedText { color: #8E94A3; font-size: 11px; }"
		"QLabel#errText { color: #F59E9E; font-size: 11px; font-weight: 600; }"
		"QLabel#emptyState { color: #8E94A3; font-size: 12px; padding: 24px 14px; }"
		"QLabel#monoCount { background: #20232B; color: #ECEEF2; border: 1px solid #262933; "
		"  border-radius: 4px; padding: 1px 6px; font-size: 11px; font-weight: 600; }"
		// Status pills (strictly semantic)
		"QLabel#pillIdle { background: #20232B; color: #8E94A3; border: 1px solid #262933; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 600; }"
		"QLabel#pillLive { background: #E5484D; color: #FFFFFF; border: 1px solid #E5484D; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		"QLabel#pillOk { background: rgba(46,182,125,36); color: #5BD6A1; border: 1px solid #2EB67D; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		"QLabel#pillWarn { background: rgba(212,167,44,34); color: #E8C55A; border: 1px solid #D4A72C; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		"QLabel#pillInfo { background: rgba(78,161,243,32); color: #7CC0FA; border: 1px solid #4EA1F3; "
		"  border-radius: 4px; padding: 2px 7px; font-size: 11px; font-weight: 700; }"
		// Inputs
		"QLineEdit, QComboBox, QSpinBox { background: #181A20; color: #ECEEF2; border: 1px solid #262933; "
		"  border-radius: 4px; padding: 6px 9px; font-size: 12px; }"
		"QLineEdit:hover, QComboBox:hover, QSpinBox:hover { border-color: #3B4050; }"
		"QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color: #D4A72C; background: #14161B; }"
		"QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled { color: #5C6270; background: #14161B; }"
		"QComboBox QAbstractItemView { background: #181A20; color: #ECEEF2; border: 1px solid #262933; "
		"  selection-background-color: rgba(212,167,44,45); selection-color: #FFFFFF; }"
		"QCheckBox { color: #C5C9D3; font-size: 12px; spacing: 7px; }"
		// Tactile console buttons
		"QPushButton { background: #181A20; color: #ECEEF2; border: 1px solid #2A2E3A; "
		"  border-radius: 4px; padding: 6px 10px; font-size: 12px; font-weight: 600; }"
		"QPushButton:hover { background: #20232B; border-color: #454B5E; color: #FFFFFF; }"
		"QPushButton:pressed { background: #14161B; }"
		"QPushButton:checked { background: rgba(212,167,44,34); border-color: #D4A72C; color: #F7E19C; }"
		"QPushButton:disabled { background: #14161B; border-color: #20232B; color: #565C6B; }"
		// Primary action (Durian Gold)
		"QPushButton#btnAccent { background: #D4A72C; border: 1px solid #E2B944; color: #111216; font-weight: 700; }"
		"QPushButton#btnAccent:hover { background: #E2B944; color: #111216; }"
		"QPushButton#btnAccent:disabled { background: #262933; border-color: #262933; color: #5C6270; }"
		// Semantic broadcast switches
		"QPushButton#btnStart { background: #162B23; border: 1px solid #2EB67D; color: #C8F5E1; font-weight: 700; }"
		"QPushButton#btnStart:hover { background: #1D3A2F; color: #FFFFFF; }"
		"QPushButton#btnDanger { background: #3A1619; border: 1px solid #E5484D; color: #FFD8D9; font-weight: 700; }"
		"QPushButton#btnDanger:hover { background: #4F1D21; color: #FFFFFF; }"
		"QPushButton#btnDangerSolid { background: #C7363B; border: 1px solid #E5484D; color: #FFFFFF; font-weight: 700; }"
		"QPushButton#btnDangerSolid:hover { background: #DC4146; }"
		"QPushButton#btnInfo { background: #162436; border: 1px solid #4EA1F3; color: #D3E9FD; font-weight: 600; }"
		"QPushButton#btnInfo:hover { background: #1E324B; color: #FFFFFF; }"
		"QPushButton#btnQuiet { background: transparent; border: 1px solid transparent; color: #8E94A3; padding: 4px 7px; font-size: 11px; }"
		"QPushButton#btnQuiet:hover { background: #20232B; border-color: #2A2E3A; color: #ECEEF2; }"
		"QPushButton#btnQuiet:checked { background: rgba(212,167,44,30); border-color: #D4A72C; color: #F7E19C; }"
		// Segmented filter tabs
		"QPushButton#segBtn { background: #181A20; color: #8E94A3; border: 1px solid #262933; "
		"  border-radius: 4px; padding: 4px 8px; font-size: 11px; font-weight: 600; }"
		"QPushButton#segBtn:hover { color: #ECEEF2; border-color: #3B4050; }"
		"QPushButton#segBtn:checked { background: #242731; color: #ECEEF2; border-color: #D4A72C; }"
		// Lists & Tabs
		"QListView, QListWidget { background: #111216; border: none; outline: none; }"
		"QListWidget#panelList { background: #14161B; border: 1px solid #262933; border-radius: 5px; padding: 3px; }"
		"QListWidget#panelList::item { padding: 6px 8px; border-radius: 4px; color: #ECEEF2; font-size: 12px; }"
		"QListWidget#panelList::item:hover { background: #1E2129; }"
		"QListWidget#panelList::item:selected { background: rgba(212,167,44,38); color: #FFFFFF; }"
		"QTabWidget::pane { border: none; background: #111216; }"
		"QTabBar::tab { background: transparent; color: #8E94A3; border: none; border-bottom: 2px solid transparent; "
		"  padding: 7px 12px; font-size: 12px; font-weight: 600; }"
		"QTabBar::tab:hover { color: #ECEEF2; }"
		"QTabBar::tab:selected { color: #ECEEF2; border-bottom: 2px solid #D4A72C; }"
		"QScrollArea { background: transparent; border: none; }");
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
