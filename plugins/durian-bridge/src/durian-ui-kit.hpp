/******************************************************************************
    Durian Streaming Studio — Shared Native Qt 6 UI Kit (SVG Icons, Fonts, Toast)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QLabel>
#include <QString>
#include <QTimer>

namespace durian::ui {

// ── Durian Nocturne Brass · Bespoke Hallmark Design Tokens ──
namespace palette {
constexpr const char *kCanvas = "#0C0E13";        // Obsidian Ink (deep broadcast recess)
constexpr const char *kSurface = "#13161F";       // Elevated Slate (cards, strips, inputs)
constexpr const char *kSurfaceHover = "#191D29";  // Tactile hover surface
constexpr const char *kBorder = "#262C3D";        // Crisp Hairline Seam
constexpr const char *kInk = "#F3EFE6";           // Warm Studio Ivory (primary text)
constexpr const char *kMuted = "#8F98AC";         // Cool Pewter (secondary metadata)
constexpr const char *kAccent = "#E8B93C";        // Burnished Brass-Amber (signature Durian)
constexpr const char *kAccentHover = "#F2C956";   // Luminous Brass hover
constexpr const char *kTally = "#F04E4E";         // Live Coral (LIVE / REC / Alert)
constexpr const char *kSignal = "#27C281";        // Studio Jade (Connected / Active)
constexpr const char *kInfo = "#4CA8F5";          // Telemetry Sky (Replay / Info)
} // namespace palette

// Shared base QSS for all 11 native Qt 6 docks (zero duplication, consistent tokens)
QString consoleBaseStyleSheet();

// Cross-platform system fonts (no hardcoded Windows-only font assumptions)
QFont uiFont(int pointSize = 9, QFont::Weight weight = QFont::Normal);
QFont monoFont(int pointSize = 9, QFont::Weight weight = QFont::Bold);

// Helper to update dynamic state property and repolish cleanly (Qt 6 idiomatic)
void setWidgetRole(QWidget *w, const QString &objectName);

// Crisp vector SVG icon rendered via Qt6::Svg with tint color (HiDPI-aware)
QIcon svgIcon(const char *svgPathData, const QColor &color = QColor(226, 232, 240), int sizePx = 16);

// Built-in minimal stroke SVG paths (24x24 viewBox, Lucide-style)
namespace icons {
constexpr const char *kPlay = "<polygon points='6,4 20,12 6,20' fill='currentColor'/>";
constexpr const char *kStop = "<rect x='5' y='5' width='14' height='14' rx='2' fill='currentColor'/>";
constexpr const char *kRecord = "<circle cx='12' cy='12' r='7' fill='currentColor'/>";
constexpr const char *kBolt = "<polygon points='13,2 4,14 11,14 10,22 20,10 13,10' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kSliders = "<line x1='4' y1='6' x2='20' y2='6' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
				 "<circle cx='9' cy='6' r='2' fill='currentColor'/>"
				 "<line x1='4' y1='12' x2='20' y2='12' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
				 "<circle cx='15' cy='12' r='2' fill='currentColor'/>"
				 "<line x1='4' y1='18' x2='20' y2='18' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
				 "<circle cx='10' cy='18' r='2' fill='currentColor'/>";
constexpr const char *kSwap = "<path d='M7 7h11l-3-3M17 17H6l3 3' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kChat = "<path d='M21 15a2 2 0 0 1-2 2H8l-5 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kMicOn = "<rect x='9' y='2' width='6' height='12' rx='3' fill='none' stroke='currentColor' stroke-width='2'/>"
			       "<path d='M5 10a7 7 0 0 0 14 0M12 17v4M8 21h8' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kMicOff = "<rect x='9' y='2' width='6' height='12' rx='3' fill='none' stroke='currentColor' stroke-width='2'/>"
				"<path d='M5 10a7 7 0 0 0 14 0M12 17v4M3 3l18 18' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kSpeakerOn = "<polygon points='11,5 6,9 2,9 2,15 6,15 11,19' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
				   "<path d='M15.5 8.5a5 5 0 0 1 0 7M18.5 5.5a9 9 0 0 1 0 13' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kSpeakerOff = "<polygon points='11,5 6,9 2,9 2,15 6,15 11,19' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
				    "<path d='M22 9l-6 6M16 9l6 6' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kEye = "<path d='M2 12s4-7 10-7 10 7 10 7-4 7-10 7-10-7-10-7z' fill='none' stroke='currentColor' stroke-width='2'/>"
			     "<circle cx='12' cy='12' r='3' fill='none' stroke='currentColor' stroke-width='2'/>";
constexpr const char *kEdit = "<path d='M12 20h9M16.5 3.5a2.1 2.1 0 0 1 3 3L7 19l-4 1 1-4z' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kClose = "<path d='M18 6L6 18M6 6l12 12' fill='none' stroke='currentColor' stroke-width='2.2' stroke-linecap='round'/>";
constexpr const char *kFlag = "<path d='M5 21V4m0 0h12l-2 5 2 5H5' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kTv = "<rect x='3' y='6' width='18' height='13' rx='2' fill='none' stroke='currentColor' stroke-width='2'/>"
			    "<path d='M8 2l4 4 4-4' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kStar = "<polygon points='12,2 15,9 22,9 16.5,14 18.5,21 12,17 5.5,21 7.5,14 2,9 9,9' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kHeart = "<path d='M20.8 4.6a5.5 5.5 0 0 0-7.8 0L12 5.7l-1-1.1a5.5 5.5 0 0 0-7.8 7.8l1 1.1L12 21.3l7.8-7.8 1-1.1a5.5 5.5 0 0 0 0-7.8z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kClock = "<circle cx='12' cy='12' r='9' fill='none' stroke='currentColor' stroke-width='2'/>"
			       "<path d='M12 7v5l3 2' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kSmile = "<circle cx='12' cy='12' r='9' fill='none' stroke='currentColor' stroke-width='2'/>"
			       "<path d='M8 14s1.5 2 4 2 4-2 4-2' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
			       "<circle cx='9' cy='10' r='1' fill='currentColor'/><circle cx='15' cy='10' r='1' fill='currentColor'/>";
constexpr const char *kTrash = "<path d='M3 6h18M8 6V4h8v2M6 6l1 14h10l1-14' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kShield = "<path d='M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kLayers = "<polygon points='12,2 2,7 12,12 22,7' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
				  "<polyline points='2,12 12,17 22,12' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
				  "<polyline points='2,17 12,22 22,17' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kPen = "<path d='M12 19l7-7 3 3-7 7-3-3z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
			     "<path d='M18 13l-1.5-7.5L2 2l3.5 14.5L13 18l5-5z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kSmartphone = "<rect x='6' y='2' width='12' height='20' rx='2' fill='none' stroke='currentColor' stroke-width='2'/>"
				    "<line x1='12' y1='18' x2='12.01' y2='18' stroke='currentColor' stroke-width='2.5' stroke-linecap='round'/>";
constexpr const char *kDucking = "<path d='M3 12h3l2-6 3 12 2-6h3' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
				 "<path d='M19 9l2 3-2 3' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kTwitch = "<path d='M4 3h17v11l-4 4h-4l-3 3v-3H6l-2-2V3zm14 9V5H7v9h3v2l2-2h4l2-2z' fill='currentColor'/>"
				"<rect x='11' y='7' width='1.8' height='4.5' fill='currentColor'/>"
				"<rect x='15' y='7' width='1.8' height='4.5' fill='currentColor'/>";
constexpr const char *kYouTube = "<path d='M21.8 8.2a2.6 2.6 0 0 0-1.8-1.9C18.3 5.8 12 5.8 12 5.8s-6.3 0-8 .5a2.6 2.6 0 0 0-1.8 1.9C1.7 9.9 1.7 12 1.7 12s0 2.1.5 3.8a2.6 2.6 0 0 0 1.8 1.9c1.7.5 8 .5 8 .5s6.3 0 8-.5a2.6 2.6 0 0 0 1.8-1.9c.5-1.7.5-3.8.5-3.8s0-2.1-.5-3.8z' fill='currentColor'/>"
				 "<polygon points='10,9.2 15.6,12 10,14.8' fill='#111216'/>";
constexpr const char *kKick = "<path d='M4 3h5v6h2V7h2V5h2V3h5v5h-2v2h-2v4h2v2h2v5h-5v-2h-2v-2h-2v-2H9v6H4V3z' fill='currentColor'/>";
constexpr const char *kGift = "<polyline points='20 12 20 22 4 22 4 12' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
			      "<rect x='2' y='7' width='20' height='5' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
			      "<line x1='12' y1='22' x2='12' y2='7' stroke='currentColor' stroke-width='2'/>"
			      "<path d='M12 7H7.5a2.5 2.5 0 0 1 0-5C11 2 12 7 12 7zM12 7h4.5a2.5 2.5 0 0 0 0-5C13 2 12 7 12 7z' fill='none' stroke='currentColor' stroke-width='2'/>";
constexpr const char *kSpark = "<path d='M12 2l2.4 7.2L22 12l-7.6 2.8L12 22l-2.4-7.2L2 12l7.6-2.8z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>";
constexpr const char *kChart = "<line x1='18' y1='20' x2='18' y2='10' stroke='currentColor' stroke-width='2.2' stroke-linecap='round'/>"
			       "<line x1='12' y1='20' x2='12' y2='4' stroke='currentColor' stroke-width='2.2' stroke-linecap='round'/>"
			       "<line x1='6' y1='20' x2='6' y2='14' stroke='currentColor' stroke-width='2.2' stroke-linecap='round'/>";
constexpr const char *kBroadcast = "<path d='M4.9 19.1C1 15.2 1 8.8 4.9 4.9M7.8 16.2c-2.3-2.3-2.3-6.1 0-8.5M19.1 4.9c3.9 3.9 3.9 10.3 0 14.2M16.2 7.8c2.3 2.3 2.3 6.1 0 8.5' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
				   "<circle cx='12' cy='12' r='2' fill='currentColor'/>";
constexpr const char *kMusic = "<path d='M9 18V5l12-2v13' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
			       "<circle cx='6' cy='18' r='3' fill='none' stroke='currentColor' stroke-width='2'/>"
			       "<circle cx='18' cy='16' r='3' fill='none' stroke='currentColor' stroke-width='2'/>";
constexpr const char *kMegaphone = "<path d='M3 11v2a2 2 0 0 0 2 2h2l5 4V5L7 9H5a2 2 0 0 0-2 2z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
				   "<path d='M16 9a4 4 0 0 1 0 6M19 6.5a7.5 7.5 0 0 1 0 11' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kGrid = "<rect x='3' y='3' width='7' height='7' rx='1' fill='none' stroke='currentColor' stroke-width='2'/>"
			      "<rect x='14' y='3' width='7' height='7' rx='1' fill='none' stroke='currentColor' stroke-width='2'/>"
			      "<rect x='3' y='14' width='7' height='7' rx='1' fill='none' stroke='currentColor' stroke-width='2'/>"
			      "<rect x='14' y='14' width='7' height='7' rx='1' fill='none' stroke='currentColor' stroke-width='2'/>";
constexpr const char *kDownload = "<path d='M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
				  "<polyline points='7 10 12 15 17 10' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
				  "<line x1='12' y1='15' x2='12' y2='3' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kTerminal = "<polyline points='4 17 10 11 4 5' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
				  "<line x1='12' y1='19' x2='20' y2='19' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";
constexpr const char *kSettings = "<circle cx='12' cy='12' r='3' fill='none' stroke='currentColor' stroke-width='2'/>"
				  "<path d='M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z' fill='none' stroke='currentColor' stroke-width='1.8'/>";
constexpr const char *kPlus = "<line x1='12' y1='5' x2='12' y2='19' stroke='currentColor' stroke-width='2.4' stroke-linecap='round'/>"
			      "<line x1='5' y1='12' x2='19' y2='12' stroke='currentColor' stroke-width='2.4' stroke-linecap='round'/>";
constexpr const char *kRefresh = "<polyline points='23 4 23 10 17 10' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
				 "<path d='M20.49 15a9 9 0 1 1-2.12-9.36L23 10' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>";
constexpr const char *kCopy = "<rect x='9' y='9' width='13' height='13' rx='2' fill='none' stroke='currentColor' stroke-width='2'/>"
			      "<path d='M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1' fill='none' stroke='currentColor' stroke-width='2'/>";
} // namespace icons

class DurianToast : public QLabel {
	Q_OBJECT

public:
	explicit DurianToast(QWidget *parent = nullptr);
	void showMessage(const QString &msg, bool isAlert = false, int durationMs = 2800);

private:
	QTimer *m_timer = nullptr;
};

} // namespace durian::ui
