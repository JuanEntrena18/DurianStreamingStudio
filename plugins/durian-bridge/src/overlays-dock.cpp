/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Visual Game Overlays Gallery
    Responsive visual card grid (QPainter mini-previews), Pack/Type/Orientation
    filters & 1-Click direct libobs Browser Source injection (auto 16:9 / 9:16)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "overlays-dock.hpp"
#include "durian-api-client.hpp"
#include "durian-ui-kit.hpp"
#include "engine-manager.hpp"
#include "scene-injector.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QSet>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace durian {

namespace {

OverlayEntry classifyOverlay(const QString &relPath)
{
	OverlayEntry e;
	e.relPath = relPath;
	const QFileInfo fi(relPath);
	const QString rawBase = fi.completeBaseName();
	const QString low = relPath.toLower();

	e.isVertical = low.contains("vertical");

	// 1. Detect Theme / Pack + signature dual-tone preview palette
	if (low.contains("cyberpunk")) {
		e.packKey = QStringLiteral("cyberpunk");
		e.packLabel = QStringLiteral("Cyberpunk");
		e.primaryColor = QColor("#FACC15");
		e.secondaryColor = QColor("#22D3EE");
	} else if (low.contains("fortnite")) {
		e.packKey = QStringLiteral("fortnite");
		e.packLabel = QStringLiteral("Fortnite");
		e.primaryColor = QColor("#38BDF8");
		e.secondaryColor = QColor("#818CF8");
	} else if (low.contains("radio_")) {
		e.packKey = QStringLiteral("radio");
		e.packLabel = QStringLiteral("Radio en Directo");
		e.primaryColor = QColor("#F5A623");
		e.secondaryColor = QColor("#FF3B30");
	} else if (low.contains("wow_forever")) {
		e.packKey = QStringLiteral("wow_forever");
		e.packLabel = QStringLiteral("WoW: Forever");
		e.primaryColor = QColor("#F5C542");
		e.secondaryColor = QColor("#38BDF8");
	} else if (low.contains("wow-alliance")) {
		e.packKey = QStringLiteral("wow_alliance");
		e.packLabel = QStringLiteral("WoW Alianza");
		e.primaryColor = QColor("#3B82F6");
		e.secondaryColor = QColor("#EAB308");
	} else if (low.contains("wow-horde") || low.contains("horda") || low.contains("wow_")) {
		e.packKey = QStringLiteral("wow_horde");
		e.packLabel = QStringLiteral("WoW Horda");
		e.primaryColor = QColor("#DC2626");
		e.secondaryColor = QColor("#F59E0B");
	} else if (low.contains("8bits") || low.contains("8_bits")) {
		e.packKey = QStringLiteral("retro8");
		e.packLabel = QStringLiteral("Retro 8-Bits");
		e.primaryColor = QColor("#22C55E");
		e.secondaryColor = QColor("#EC4899");
	} else if (low.contains("retrowave")) {
		e.packKey = QStringLiteral("retrowave");
		e.packLabel = QStringLiteral("Retrowave");
		e.primaryColor = QColor("#F43F5E");
		e.secondaryColor = QColor("#A855F7");
	} else if (low.contains("win95") || low.contains("windows_95") || low.contains("retro_95")) {
		e.packKey = QStringLiteral("win95");
		e.packLabel = QStringLiteral("Windows 95");
		e.primaryColor = QColor("#14B8A6");
		e.secondaryColor = QColor("#CBD5E1");
	} else if (low.contains("sci_fi") || low.contains("t_ctica") || low.contains("t_ctico") ||
		   low.contains("tactical") || low.contains("bsg") || low.contains("arc_") ||
		   low.contains("valorant")) {
		e.packKey = QStringLiteral("scifi");
		e.packLabel = QStringLiteral("Sci-Fi / Táctico");
		e.primaryColor = QColor("#06B6D4");
		e.secondaryColor = QColor("#64748B");
	} else if (low.startsWith("dj-") || low.contains("/dj-")) {
		e.packKey = QStringLiteral("dj");
		e.packLabel = QStringLiteral("DJ / Música");
		e.primaryColor = QColor("#C084FC");
		e.secondaryColor = QColor("#FB7185");
	} else {
		e.packKey = QStringLiteral("utilities");
		e.packLabel = QStringLiteral("Utilidades");
		e.primaryColor = QColor("#D4A72C");
		e.secondaryColor = QColor("#4EA1F3");
	}

	// 2. Detect Overlay Kind (layout type)
	if (low.contains("alerta") || low.contains("alerts")) {
		e.kind = OverlayKind::Alerts;
		e.kindLabel = QStringLiteral("Alertas");
	} else if (low.contains("chat_independiente") || low.contains("-chat")) {
		e.kind = OverlayKind::Chat;
		e.kindLabel = QStringLiteral("Chat");
	} else if (low.contains("just_chatting") || low.contains("webcam") || low.contains("banner") ||
		   low.contains("chroma")) {
		e.kind = OverlayKind::JustChatting;
		e.kindLabel = QStringLiteral("Just Chatting");
	} else if (low.contains("brb") || low.contains("comienzo") || low.contains("inicio") ||
		   low.contains("intro") || low.contains("starting") || low.contains("despedida") ||
		   low.contains("ending") || low.contains("final") || low.contains("transition") ||
		   low == "start.html" || low.endsWith("-start.html")) {
		e.kind = OverlayKind::SceneSlate;
		e.kindLabel = QStringLiteral("Escenas / BRB");
	} else if (low.contains("ads") || low.contains("calendar") || low.contains("diary") ||
		   low.contains("subathon") || low.contains("speedrun") || low.contains("vibe-daemon")) {
		e.kind = OverlayKind::Widget;
		e.kindLabel = QStringLiteral("Widgets");
	} else {
		e.kind = OverlayKind::Gameplay;
		e.kindLabel = QStringLiteral("Gameplay");
	}

	// 3. Build clean, human-readable title
	QString clean = rawBase;
	clean.replace("t_ctica", "tactica");
	clean.replace("t_ctico", "tactico");
	clean.replace("8_bits", "8-bits");
	clean.replace("8bits-", "");
	clean.replace("wow-alliance-", "");
	clean.replace("wow-horde-", "");
	clean.replace("dj-", "");
	clean.replace("arc_", "");
	clean.replace("overlay_", "");
	clean.replace("_horizontal", "");
	clean.replace("_vertical", "");
	clean.replace("-vertical", "");
	clean.replace('-', ' ');
	clean.replace('_', ' ');

	QStringList words = clean.split(' ', Qt::SkipEmptyParts);
	for (QString &w : words) {
		if (w.compare("brb", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("BRB");
		} else if (w.compare("hud", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("HUD");
		} else if (w.compare("tv", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("TV");
		} else if (w.compare("vhs", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("VHS");
		} else if (w.compare("bsg", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("BSG");
		} else if (w.compare("api", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("API");
		} else if (w.compare("tactica", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("Táctica");
		} else if (w.compare("tactico", Qt::CaseInsensitive) == 0) {
			w = QStringLiteral("Táctico");
		} else if (!w.isEmpty()) {
			w[0] = w[0].toUpper();
		}
	}
	e.displayName = words.isEmpty() ? rawBase : words.join(' ');
	return e;
}

// ─────────────────────────────────────────────────────────────────────────────
// OverlayCardDelegate — Visual Thumbnail Card with Procedural Layout Wireframe
// ─────────────────────────────────────────────────────────────────────────────

class OverlayCardDelegate : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

	QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
	{
		return QSize(166, 126);
	}

	void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		p->save();
		p->setRenderHint(QPainter::Antialiasing, true);

		const QString name = index.data(OverlayCatalogModel::NameRole).toString();
		const QString packLabel = index.data(OverlayCatalogModel::PackLabelRole).toString();
		const auto kind = static_cast<OverlayKind>(index.data(OverlayCatalogModel::KindRole).toInt());
		const bool isVert = index.data(OverlayCatalogModel::VerticalRole).toBool();
		const QColor c1 = index.data(OverlayCatalogModel::PrimaryColorRole).value<QColor>();
		const QColor c2 = index.data(OverlayCatalogModel::SecondaryColorRole).value<QColor>();

		const bool selected = (option.state & QStyle::State_Selected) != 0;
		const bool hovered = (option.state & QStyle::State_MouseOver) != 0;

		const QRectF card = QRectF(option.rect).adjusted(4, 4, -4, -4);
		QPainterPath cardPath;
		cardPath.addRoundedRect(card, 6.0, 6.0);

		p->fillPath(cardPath, selected ? QColor("#21232C") : (hovered ? QColor("#1C1F27") : QColor("#16181E")));
		p->setPen(QPen(selected ? QColor("#D4A72C") : (hovered ? QColor("#454B5E") : QColor("#262933")),
			       selected ? 1.5 : 1.0));
		p->drawPath(cardPath);

		// ── 1. VISUAL PREVIEW THUMBNAIL STAGE (TOP 68px) ──
		const QRectF stage(card.left() + 5, card.top() + 5, card.width() - 10, 64);
		QPainterPath stagePath;
		stagePath.addRoundedRect(stage, 4.0, 4.0);

		QLinearGradient bgGrad(stage.topLeft(), stage.bottomRight());
		QColor dark1 = c1.darker(520);
		QColor dark2 = c2.darker(560);
		dark1.setAlpha(255);
		dark2.setAlpha(255);
		bgGrad.setColorAt(0.0, dark1);
		bgGrad.setColorAt(1.0, dark2);
		p->fillPath(stagePath, bgGrad);

		// Draw crisp wireframe preview matching aspect ratio (16:9 vs 9:16) and overlay kind
		p->save();
		p->setClipPath(stagePath);

		const QRectF frame = isVert ? QRectF(stage.center().x() - 17, stage.top() + 5, 34, stage.height() - 10)
					    : QRectF(stage.left() + 10, stage.top() + 7, stage.width() - 20, stage.height() - 14);

		p->setPen(QPen(QColor(255, 255, 255, 42), 1.0));
		p->setBrush(QColor(12, 13, 18, 175));
		p->drawRoundedRect(frame, 3.0, 3.0);

		QColor accentFill = c1;
		accentFill.setAlpha(205);
		QColor accentSoft = c2;
		accentSoft.setAlpha(165);

		switch (kind) {
		case OverlayKind::Gameplay: {
			// Bottom HUD bar + corner webcam frame
			p->setPen(Qt::NoPen);
			p->setBrush(accentFill);
			p->drawRoundedRect(QRectF(frame.left() + 4, frame.bottom() - 8, frame.width() - 8, 4), 1.5, 1.5);
			const qreal camW = isVert ? frame.width() - 8 : 26.0;
			const qreal camH = isVert ? 14.0 : 16.0;
			p->setPen(QPen(c1, 1.2));
			p->setBrush(QColor(c2.red(), c2.green(), c2.blue(), 65));
			p->drawRoundedRect(QRectF(frame.right() - camW - 4, frame.top() + 4, camW, camH), 2.0, 2.0);
			break;
		}
		case OverlayKind::JustChatting: {
			// Split camera + chat panel
			p->setPen(QPen(c1, 1.2));
			p->setBrush(QColor(c1.red(), c1.green(), c1.blue(), 50));
			if (isVert) {
				p->drawRoundedRect(QRectF(frame.left() + 4, frame.top() + 4, frame.width() - 8, 22), 2, 2);
				p->setPen(Qt::NoPen);
				p->setBrush(accentSoft);
				p->drawRoundedRect(QRectF(frame.left() + 4, frame.top() + 29, frame.width() - 8, 16), 2, 2);
			} else {
				const qreal splitW = frame.width() * 0.58;
				p->drawRoundedRect(QRectF(frame.left() + 4, frame.top() + 5, splitW - 4, frame.height() - 10), 2, 2);
				p->setPen(QPen(c2, 1.0));
				p->setBrush(QColor(c2.red(), c2.green(), c2.blue(), 45));
				p->drawRoundedRect(
					QRectF(frame.left() + splitW + 4, frame.top() + 5, frame.width() - splitW - 8, frame.height() - 10),
					2, 2);
			}
			break;
		}
		case OverlayKind::Alerts: {
			// Centered alert banner + badge dot
			const QRectF banner(frame.center().x() - (isVert ? 12 : 34), frame.center().y() - 8,
					    isVert ? 24 : 68, 16);
			p->setPen(QPen(c1, 1.3));
			p->setBrush(QColor(c1.red(), c1.green(), c1.blue(), 70));
			p->drawRoundedRect(banner, 4.0, 4.0);
			p->setPen(Qt::NoPen);
			p->setBrush(c2);
			p->drawEllipse(QPointF(banner.left() + 7, banner.center().y()), 3.0, 3.0);
			break;
		}
		case OverlayKind::SceneSlate: {
			// Broadcast slate bars centered
			p->setPen(Qt::NoPen);
			p->setBrush(accentFill);
			const qreal barW = frame.width() * 0.62;
			p->drawRoundedRect(QRectF(frame.center().x() - barW * 0.5, frame.center().y() - 5, barW, 5), 2, 2);
			p->setBrush(accentSoft);
			const qreal subW = frame.width() * 0.38;
			p->drawRoundedRect(QRectF(frame.center().x() - subW * 0.5, frame.center().y() + 3, subW, 3.5), 1.5, 1.5);
			break;
		}
		case OverlayKind::Chat: {
			// Stacked message bars
			p->setPen(Qt::NoPen);
			for (int i = 0; i < 4; ++i) {
				const qreal y = frame.top() + 6 + i * 9;
				if (y + 5 > frame.bottom() - 4) break;
				const qreal wFrac = (i % 2 == 0) ? 0.72 : 0.54;
				p->setBrush(i == 0 ? accentFill : accentSoft);
				p->drawRoundedRect(QRectF(frame.left() + 5, y, (frame.width() - 10) * wFrac, 4.5), 2, 2);
			}
			break;
		}
		case OverlayKind::Widget: {
			// Modular data widget strip
			p->setPen(QPen(c1, 1.1));
			p->setBrush(QColor(c1.red(), c1.green(), c1.blue(), 45));
			p->drawRoundedRect(frame.adjusted(8, 10, -8, -10), 4.0, 4.0);
			p->setPen(Qt::NoPen);
			p->setBrush(c2);
			p->drawRoundedRect(QRectF(frame.left() + 13, frame.center().y() - 2, frame.width() * 0.45, 4), 2, 2);
			break;
		}
		}

		// Top-right aspect badge (16:9 or 9:16) inside stage
		const QString aspectStr = isVert ? QStringLiteral("9:16") : QStringLiteral("16:9");
		const QRectF aspRect(stage.right() - 32, stage.top() + 4, 28, 14);
		p->setPen(Qt::NoPen);
		p->setBrush(isVert ? QColor(212, 167, 44, 225) : QColor(17, 18, 22, 210));
		p->drawRoundedRect(aspRect, 3.0, 3.0);
		p->setFont(ui::monoFont(7, QFont::Bold));
		p->setPen(isVert ? QColor("#111216") : QColor("#ECEEF2"));
		p->drawText(aspRect, Qt::AlignCenter, aspectStr);

		p->restore();

		// ── 2. CLEAN TITLE & PACK SUBTITLE (BOTTOM 46px) ──
		const qreal textLeft = card.left() + 7.0;
		const qreal textW = card.width() - 14.0;

		QFont titleFont = ui::uiFont(9, QFont::DemiBold);
		p->setFont(titleFont);
		p->setPen(QColor("#ECEEF2"));
		const QString elidedName =
			QFontMetrics(titleFont).elidedText(name, Qt::ElideRight, static_cast<int>(textW));
		p->drawText(QRectF(textLeft, stage.bottom() + 5, textW, 18), Qt::AlignLeft | Qt::AlignVCenter, elidedName);

		// Pack dot + pack label + hover hint
		p->setPen(Qt::NoPen);
		p->setBrush(c1);
		p->drawEllipse(QRectF(textLeft, stage.bottom() + 28, 7, 7));

		QFont subFont = ui::uiFont(8, QFont::Normal);
		p->setFont(subFont);
		p->setPen(QColor("#8E94A3"));
		const QString elidedPack =
			QFontMetrics(subFont).elidedText(packLabel, Qt::ElideRight, static_cast<int>(textW - 44));
		p->drawText(QRectF(textLeft + 11, stage.bottom() + 23, textW - 44, 16), Qt::AlignLeft | Qt::AlignVCenter,
			    elidedPack);

		if (hovered || selected) {
			p->setFont(ui::uiFont(8, QFont::Bold));
			p->setPen(QColor("#D4A72C"));
			p->drawText(QRectF(textLeft, stage.bottom() + 23, textW, 16), Qt::AlignRight | Qt::AlignVCenter,
				    "+ 1 clic");
		}

		p->restore();
	}
};

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// OverlayCatalogModel & OverlayFilterProxyModel
// ─────────────────────────────────────────────────────────────────────────────

OverlayCatalogModel::OverlayCatalogModel(QObject *parent) : QAbstractListModel(parent) {}

int OverlayCatalogModel::rowCount(const QModelIndex &parent) const
{
	return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant OverlayCatalogModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
		return {};
	}
	const OverlayEntry &e = m_entries[index.row()];
	switch (role) {
	case Qt::DisplayRole:
	case NameRole:
		return e.displayName;
	case PackKeyRole:
		return e.packKey;
	case PackLabelRole:
		return e.packLabel;
	case KindRole:
		return static_cast<int>(e.kind);
	case KindLabelRole:
		return e.kindLabel;
	case VerticalRole:
		return e.isVertical;
	case PrimaryColorRole:
		return e.primaryColor;
	case SecondaryColorRole:
		return e.secondaryColor;
	case RelPathRole:
		return e.relPath;
	default:
		return {};
	}
}

void OverlayCatalogModel::setEntries(QVector<OverlayEntry> entries)
{
	beginResetModel();
	m_entries = std::move(entries);
	endResetModel();
}

OverlayFilterProxyModel::OverlayFilterProxyModel(QObject *parent) : QSortFilterProxyModel(parent) {}

void OverlayFilterProxyModel::setSearchText(const QString &text)
{
	const QString t = text.trimmed();
	if (m_search == t) return;
	beginFilterChange();
	m_search = t;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void OverlayFilterProxyModel::setPackFilter(const QString &packKey)
{
	if (m_pack == packKey) return;
	beginFilterChange();
	m_pack = packKey;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void OverlayFilterProxyModel::setKindFilter(int kindInt)
{
	if (m_kind == kindInt) return;
	beginFilterChange();
	m_kind = kindInt;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void OverlayFilterProxyModel::setOrientationFilter(int orient)
{
	if (m_orient == orient) return;
	beginFilterChange();
	m_orient = orient;
	endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

bool OverlayFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);

	if (m_pack != "all" && idx.data(OverlayCatalogModel::PackKeyRole).toString() != m_pack) {
		return false;
	}
	if (m_kind >= 0 && idx.data(OverlayCatalogModel::KindRole).toInt() != m_kind) {
		return false;
	}
	if (m_orient == 1 && idx.data(OverlayCatalogModel::VerticalRole).toBool()) {
		return false;
	}
	if (m_orient == 2 && !idx.data(OverlayCatalogModel::VerticalRole).toBool()) {
		return false;
	}
	if (!m_search.isEmpty()) {
		const QString name = idx.data(OverlayCatalogModel::NameRole).toString();
		const QString pack = idx.data(OverlayCatalogModel::PackLabelRole).toString();
		const QString kind = idx.data(OverlayCatalogModel::KindLabelRole).toString();
		const QString rel = idx.data(OverlayCatalogModel::RelPathRole).toString();
		if (!name.contains(m_search, Qt::CaseInsensitive) && !pack.contains(m_search, Qt::CaseInsensitive) &&
		    !kind.contains(m_search, Qt::CaseInsensitive) && !rel.contains(m_search, Qt::CaseInsensitive)) {
			return false;
		}
	}
	return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// OverlaysDockWidget — Visual Card Gallery
// ─────────────────────────────────────────────────────────────────────────────

OverlaysDockWidget::OverlaysDockWidget(EngineManager *engine, DurianApiClient *api,
				       std::function<void()> onOpenWebGallery, QWidget *parent)
	: QWidget(parent),
	  m_engine(engine),
	  m_api(api),
	  m_onOpenWebGallery(std::move(onOpenWebGallery))
{
	setProperty("durianRoot", true);
	setMinimumSize(210, 180);
	setStyleSheet(ui::consoleBaseStyleSheet());

	m_model = new OverlayCatalogModel(this);
	m_proxy = new OverlayFilterProxyModel(this);
	m_proxy->setSourceModel(m_model);

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	// ── 1. HEADER STRIP ──
	auto *header = new QWidget(this);
	header->setObjectName("durianHeader");
	auto *hLay = new QHBoxLayout(header);
	hLay->setContentsMargins(10, 8, 10, 8);
	hLay->setSpacing(6);

	auto *icLbl = new QLabel(header);
	icLbl->setPixmap(ui::svgIcon(ui::icons::kLayers, QColor("#D4A72C"), 14).pixmap(14, 14));
	hLay->addWidget(icLbl);
	auto *title = new QLabel("Overlays", header);
	title->setObjectName("dockTitle");
	hLay->addWidget(title);

	m_countBadge = new QLabel("0", header);
	m_countBadge->setObjectName("monoCount");
	m_countBadge->setFont(ui::monoFont(9, QFont::Bold));
	hLay->addWidget(m_countBadge);
	hLay->addStretch(1);

	auto *customToggle = new QPushButton("+ URL", header);
	customToggle->setObjectName("btnQuiet");
	customToggle->setCheckable(true);
	customToggle->setToolTip("Inyectar una URL de overlay externa");
	connect(customToggle, &QPushButton::toggled, this, [this](bool on) { m_customPanel->setVisible(on); });
	hLay->addWidget(customToggle);

	auto *rescanBtn = new QPushButton("↻", header);
	rescanBtn->setObjectName("btnQuiet");
	rescanBtn->setToolTip("Re-escanear overlays locales");
	connect(rescanBtn, &QPushButton::clicked, this, &OverlaysDockWidget::scanLocalOverlays);
	hLay->addWidget(rescanBtn);

	auto *webBtn = new QPushButton("Galería web", header);
	webBtn->setObjectName("btnQuiet");
	connect(webBtn, &QPushButton::clicked, this, [this]() {
		if (m_onOpenWebGallery) m_onOpenWebGallery();
	});
	hLay->addWidget(webBtn);
	outer->addWidget(header);

	// ── 2. FILTERS STRIP (SEARCH + ORIENTATION + PACK + TYPE) ──
	auto *filtersBox = new QWidget(this);
	filtersBox->setProperty("durianRoot", true);
	auto *fLay = new QVBoxLayout(filtersBox);
	fLay->setContentsMargins(10, 8, 10, 6);
	fLay->setSpacing(6);

	auto *row1 = new QHBoxLayout();
	row1->setSpacing(5);
	m_searchEdit = new QLineEdit(filtersBox);
	m_searchEdit->setPlaceholderText("Buscar juego, estilo o escena");
	m_searchEdit->setClearButtonEnabled(true);
	connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &t) {
		m_proxy->setSearchText(t);
		updateCountAndSelection();
	});
	row1->addWidget(m_searchEdit, 1);

	const QVector<std::pair<int, QString>> orients = {{0, "Todos"}, {1, "16:9"}, {2, "9:16"}};
	for (const auto &o : orients) {
		auto *btn = new QPushButton(o.second, filtersBox);
		btn->setObjectName("segBtn");
		btn->setCheckable(true);
		btn->setChecked(o.first == 0);
		connect(btn, &QPushButton::clicked, this, [this, val = o.first, btn]() {
			for (QPushButton *b : m_orientBtns) b->setChecked(b == btn);
			m_proxy->setOrientationFilter(val);
			updateCountAndSelection();
		});
		m_orientBtns.push_back(btn);
		row1->addWidget(btn);
	}
	fLay->addLayout(row1);

	auto *row2 = new QHBoxLayout();
	row2->setSpacing(6);
	m_packCombo = new QComboBox(filtersBox);
	m_packCombo->addItem("Todos los packs", QStringLiteral("all"));
	m_packCombo->addItem("Cyberpunk", QStringLiteral("cyberpunk"));
	m_packCombo->addItem("Fortnite", QStringLiteral("fortnite"));
	m_packCombo->addItem("WoW Horda", QStringLiteral("wow_horde"));
	m_packCombo->addItem("WoW Alianza", QStringLiteral("wow_alliance"));
	m_packCombo->addItem("Retrowave", QStringLiteral("retrowave"));
	m_packCombo->addItem("Retro 8-Bits", QStringLiteral("retro8"));
	m_packCombo->addItem("Windows 95", QStringLiteral("win95"));
	m_packCombo->addItem("Sci-Fi / Táctico", QStringLiteral("scifi"));
	m_packCombo->addItem("DJ / Música", QStringLiteral("dj"));
	m_packCombo->addItem("Utilidades", QStringLiteral("utilities"));
	connect(m_packCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_proxy->setPackFilter(m_packCombo->itemData(idx).toString());
		updateCountAndSelection();
	});
	row2->addWidget(m_packCombo, 1);

	m_kindCombo = new QComboBox(filtersBox);
	m_kindCombo->addItem("Todos los tipos", -1);
	m_kindCombo->addItem("Gameplay", static_cast<int>(OverlayKind::Gameplay));
	m_kindCombo->addItem("Just Chatting", static_cast<int>(OverlayKind::JustChatting));
	m_kindCombo->addItem("Alertas", static_cast<int>(OverlayKind::Alerts));
	m_kindCombo->addItem("Escenas / BRB", static_cast<int>(OverlayKind::SceneSlate));
	m_kindCombo->addItem("Chat", static_cast<int>(OverlayKind::Chat));
	m_kindCombo->addItem("Widgets", static_cast<int>(OverlayKind::Widget));
	connect(m_kindCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
		m_proxy->setKindFilter(m_kindCombo->itemData(idx).toInt());
		updateCountAndSelection();
	});
	row2->addWidget(m_kindCombo, 1);
	fLay->addLayout(row2);

	// Collapsible custom URL bar
	m_customPanel = new QWidget(filtersBox);
	auto *cLay = new QHBoxLayout(m_customPanel);
	cLay->setContentsMargins(0, 2, 0, 0);
	cLay->setSpacing(5);
	m_customNameEdit = new QLineEdit(m_customPanel);
	m_customNameEdit->setPlaceholderText("Nombre");
	m_customNameEdit->setFixedWidth(90);
	cLay->addWidget(m_customNameEdit);

	m_customUrlEdit = new QLineEdit(m_customPanel);
	m_customUrlEdit->setPlaceholderText("https://... o http://127.0.0.1:...");
	connect(m_customUrlEdit, &QLineEdit::returnPressed, this, &OverlaysDockWidget::injectCustomUrl);
	cLay->addWidget(m_customUrlEdit, 1);

	auto *addCustBtn = new QPushButton("Añadir", m_customPanel);
	addCustBtn->setObjectName("btnAccent");
	connect(addCustBtn, &QPushButton::clicked, this, &OverlaysDockWidget::injectCustomUrl);
	cLay->addWidget(addCustBtn);
	m_customPanel->hide();
	fLay->addWidget(m_customPanel);

	outer->addWidget(filtersBox);

	// ── 3. EMPTY STATE + RESPONSIVE VISUAL CARD GRID ──
	m_emptyLabel = new QLabel(
		"No hay overlays que coincidan con el filtro.\nPrueba otro pack o pulsa '↻' para re-escanear.", this);
	m_emptyLabel->setObjectName("emptyState");
	m_emptyLabel->setAlignment(Qt::AlignCenter);
	m_emptyLabel->setWordWrap(true);
	m_emptyLabel->hide();
	outer->addWidget(m_emptyLabel);

	m_gridView = new QListView(this);
	m_gridView->setModel(m_proxy);
	m_gridView->setItemDelegate(new OverlayCardDelegate(m_gridView));
	m_gridView->setViewMode(QListView::IconMode);
	m_gridView->setFlow(QListView::LeftToRight);
	m_gridView->setWrapping(true);
	m_gridView->setResizeMode(QListView::Adjust);
	m_gridView->setMovement(QListView::Static);
	m_gridView->setUniformItemSizes(true);
	m_gridView->setSpacing(2);
	m_gridView->setMouseTracking(true);
	m_gridView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_gridView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	m_gridView->setSelectionMode(QAbstractItemView::SingleSelection);

	connect(m_gridView->selectionModel(), &QItemSelectionModel::currentChanged, this,
		[this](const QModelIndex &, const QModelIndex &) { updateCountAndSelection(); });
	connect(m_gridView, &QListView::doubleClicked, this, &OverlaysDockWidget::injectIndex);
	outer->addWidget(m_gridView, 1);

	// ── 4. STATUS TOAST + COMPACT ACTION FOOTER ──
	m_statusLabel = new QLabel(this);
	m_statusLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel->setWordWrap(true);
	m_statusLabel->hide();
	outer->addWidget(m_statusLabel);

	m_statusTimer = new QTimer(this);
	m_statusTimer->setSingleShot(true);
	connect(m_statusTimer, &QTimer::timeout, m_statusLabel, &QWidget::hide);

	auto *footer = new QWidget(this);
	footer->setObjectName("durianFooter");
	auto *footLay = new QHBoxLayout(footer);
	footLay->setContentsMargins(10, 7, 10, 7);
	footLay->setSpacing(6);

	m_injectBtn = new QPushButton("Selecciona un overlay (doble clic para añadir)", footer);
	m_injectBtn->setObjectName("btnAccent");
	m_injectBtn->setEnabled(false);
	connect(m_injectBtn, &QPushButton::clicked, this, &OverlaysDockWidget::injectSelectedOverlay);
	footLay->addWidget(m_injectBtn, 1);

	m_modularBtn = new QPushButton("Separar / Editar", footer);
	m_modularBtn->setEnabled(false);
	m_modularBtn->setToolTip("Separar componentes modulares, ocultar capas o editar datos personalizados (WoW / Fortnite)");
	connect(m_modularBtn, &QPushButton::clicked, this, &OverlaysDockWidget::openModularStudio);
	footLay->addWidget(m_modularBtn);

	m_previewBtn = new QPushButton("Vista", footer);
	m_previewBtn->setObjectName("btnQuiet");
	m_previewBtn->setEnabled(false);
	connect(m_previewBtn, &QPushButton::clicked, this, &OverlaysDockWidget::previewSelectedOverlay);
	footLay->addWidget(m_previewBtn);
	outer->addWidget(footer);

	if (m_engine) {
		connect(m_engine, &EngineManager::engineReady, this, [this](uint16_t) { scanLocalOverlays(); });
	}

	scanLocalOverlays();
}

void OverlaysDockWidget::flashStatus(const QString &msg, bool isAlert)
{
	m_statusLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border-top: 1px solid #E5484D; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border-top: 1px solid #D4A72C; "
			  "padding: 5px 8px; font-size: 11px; font-weight: 600;");
	m_statusLabel->setText(msg);
	m_statusLabel->show();
	m_statusTimer->start(2800);
}

bool OverlaysDockWidget::isModularOverlay(const QString &relPath)
{
	const QString low = relPath.toLower();
	return low.endsWith("wow_forever.html") || low.endsWith("wow-alliance-fullscreen.html") ||
	       low.endsWith("radio_playlist.html") || low.endsWith("fortnite.html") ||
	       low.endsWith("fortnite_horizontal_hud_api.html") || low.endsWith("valorant_protocol.html") ||
	       low.endsWith("sun_city.html");
}

QString OverlaysDockWidget::buildOverlayUrl(const QString &relPath, const QString &widgetId,
					    const QStringList &hiddenWidgets) const
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	const QString channel = (m_api && !m_api->channelLogin().isEmpty()) ? m_api->channelLogin() : QString();
	QString url = QStringLiteral("%1/overlays/%2?backend=%3")
			      .arg(base, relPath, QString::fromUtf8(QUrl::toPercentEncoding(base)));
	if (!channel.isEmpty()) {
		url += QStringLiteral("&channel=%1").arg(QString::fromUtf8(QUrl::toPercentEncoding(channel)));
	}
	if (!widgetId.isEmpty()) {
		url += QStringLiteral("&widget=%1").arg(QString::fromUtf8(QUrl::toPercentEncoding(widgetId)));
	} else if (!hiddenWidgets.isEmpty()) {
		url += QStringLiteral("&hide=%1")
			       .arg(QString::fromUtf8(QUrl::toPercentEncoding(hiddenWidgets.join(','))));
	}
	return url;
}

void OverlaysDockWidget::scanLocalOverlays()
{
	QVector<OverlayEntry> entries;

	const QString distDir = m_engine ? m_engine->frontendDistDir() : QString();
	if (!distDir.isEmpty()) {
		const QDir ovDir(QDir(distDir).filePath("overlays"));
		if (ovDir.exists()) {
			QDirIterator it(ovDir.absolutePath(), QStringList{"*.html"}, QDir::Files,
					QDirIterator::Subdirectories);
			while (it.hasNext()) {
				const QString fullPath = it.next();
				const QString rel = ovDir.relativeFilePath(fullPath);
				entries.push_back(classifyOverlay(rel));
			}
		}
	}

	std::sort(entries.begin(), entries.end(), [](const OverlayEntry &a, const OverlayEntry &b) {
		if (a.packLabel != b.packLabel) {
			return a.packLabel.compare(b.packLabel, Qt::CaseInsensitive) < 0;
		}
		return a.displayName.compare(b.displayName, Qt::CaseInsensitive) < 0;
	});

	m_model->setEntries(std::move(entries));
	updateCountAndSelection();
}

void OverlaysDockWidget::updateCountAndSelection()
{
	const int visible = m_proxy ? m_proxy->rowCount() : 0;
	m_countBadge->setText(QString::number(visible));
	m_emptyLabel->setVisible(visible == 0);
	m_gridView->setVisible(visible > 0);

	const QModelIndex cur = m_gridView->currentIndex();
	const QString relPath = cur.isValid() ? cur.data(OverlayCatalogModel::RelPathRole).toString() : QString();
	const bool valid = cur.isValid() && !relPath.isEmpty();
	m_injectBtn->setEnabled(valid);
	m_previewBtn->setEnabled(valid);
	m_modularBtn->setEnabled(valid);

	if (valid) {
		const bool isVert = cur.data(OverlayCatalogModel::VerticalRole).toBool();
		const QString name = cur.data(OverlayCatalogModel::NameRole).toString();
		const bool modular = isModularOverlay(relPath);
		m_injectBtn->setText(
			QStringLiteral("Inyectar %1 (%2)").arg(name, isVert ? QStringLiteral("1080×1920") : QStringLiteral("1920×1080")));
		m_modularBtn->setText(modular ? QStringLiteral("Separar (6) / Editar") : QStringLiteral("Personalizar"));
		ui::setWidgetRole(m_modularBtn, modular ? QStringLiteral("btnAccent") : QStringLiteral("btnQuiet"));
	} else {
		m_injectBtn->setText("Selecciona un overlay (doble clic para añadir)");
		m_modularBtn->setText("Separar / Editar");
		ui::setWidgetRole(m_modularBtn, QStringLiteral("btnQuiet"));
	}
}

void OverlaysDockWidget::injectIndex(const QModelIndex &proxyIdx)
{
	if (!proxyIdx.isValid()) return;
	const QString relPath = proxyIdx.data(OverlayCatalogModel::RelPathRole).toString();
	const QString name = proxyIdx.data(OverlayCatalogModel::NameRole).toString();
	const QString pack = proxyIdx.data(OverlayCatalogModel::PackLabelRole).toString();
	const bool isVert = proxyIdx.data(OverlayCatalogModel::VerticalRole).toBool();
	if (relPath.isEmpty()) return;

	const int w = isVert ? 1080 : 1920;
	const int h = isVert ? 1920 : 1080;

	QString err;
	if (SceneInjector::injectBrowserSource(QStringLiteral("Durian · %1 (%2)").arg(name, pack),
					       buildOverlayUrl(relPath), w, h, 60, false, &err)) {
		flashStatus(QStringLiteral("Añadido a la escena activa: %1 (%2×%3)").arg(name).arg(w).arg(h));
	} else {
		flashStatus(err, true);
	}
}

void OverlaysDockWidget::injectSelectedOverlay()
{
	injectIndex(m_gridView->currentIndex());
}

void OverlaysDockWidget::previewSelectedOverlay()
{
	const QModelIndex cur = m_gridView->currentIndex();
	if (!cur.isValid()) return;
	const QString relPath = cur.data(OverlayCatalogModel::RelPathRole).toString();
	if (relPath.isEmpty()) return;
	QDesktopServices::openUrl(QUrl(buildOverlayUrl(relPath)));
}

void OverlaysDockWidget::openModularStudio()
{
	const QModelIndex cur = m_gridView->currentIndex();
	if (!cur.isValid()) return;
	const QString relPath = cur.data(OverlayCatalogModel::RelPathRole).toString();
	const QString overlayName = cur.data(OverlayCatalogModel::NameRole).toString();
	const bool isVert = cur.data(OverlayCatalogModel::VerticalRole).toBool();
	const bool modular = isModularOverlay(relPath);
	if (relPath.isEmpty()) return;

	QDialog dlg(this);
	dlg.setWindowTitle(QStringLiteral("Durian OBS — Personalizar y Separar: %1").arg(overlayName));
	dlg.setMinimumSize(700, 560);
	dlg.resize(760, 620);
	dlg.setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QDialog { background: #111216; color: #ECEEF2; }"
		"QFrame#modCard { background: #181A20; border: 1px solid #262933; border-radius: 7px; }"
		"QFrame#modCard:hover { border-color: #D4A72C; }");

	auto *root = new QVBoxLayout(&dlg);
	root->setContentsMargins(14, 12, 14, 12);
	root->setSpacing(10);

	auto *statusLbl = new QLabel(&dlg);
	statusLbl->setAlignment(Qt::AlignCenter);
	statusLbl->setWordWrap(true);
	statusLbl->hide();
	auto showMsg = [&](const QString &msg, bool isErr = false) {
		statusLbl->setStyleSheet(
			isErr ? "background: #2C1518; color: #FFD8D9; border: 1px solid #E5484D; border-radius: 5px; padding: 6px; font-weight: 600;"
			      : "background: #1C1D24; color: #F7E19C; border: 1px solid #D4A72C; border-radius: 5px; padding: 6px; font-weight: 600;");
		statusLbl->setText(msg);
		statusLbl->show();
	};

	auto *tabs = new QTabWidget(&dlg);
	tabs->setDocumentMode(true);

	// ── TAB 1: COMPONENTES MODULARES Y CAPAS ──
	if (modular) {
		auto *modScroll = new QScrollArea(tabs);
		modScroll->setWidgetResizable(true);
		modScroll->setFrameShape(QFrame::NoFrame);
		auto *modPage = new QWidget(modScroll);
		modPage->setProperty("durianRoot", true);
		auto *mLay = new QVBoxLayout(modPage);
		mLay->setContentsMargins(6, 8, 8, 8);
		mLay->setSpacing(10);

		struct ModComp {
			const char *widgetId;
			const char *label;
			const char *desc;
			int width;
			int height;
		};
		static constexpr ModComp kComps[] = {
			{"stream-stats", "Datos Streaming", "Espectadores, seguidores y suscriptores en tiempo real.", 340, 210},
			{"career-stats", "Tiempo en Directo + Trayectoria", "Cronómetro en directo + estadísticas / Raider.IO.", 360, 410},
			{"chat", "Chat de Escuadrón", "Chat en vivo de Twitch y YouTube integrado.", 450, 390},
			{"recent-follow", "Último Seguidor", "Insignia con el último seguidor del canal.", 360, 120},
			{"info-bar", "Barra de Info del Directo", "Cinta inferior con estado En Directo, Emisor, Juego y Título.", 1920, 90},
			{"alerts", "Alertas en Directo", "Alertas animadas de Follow, Sub, Resub, Gift, Bits y Raids.", 860, 420},
		};

		// Visible layers strip for full 1920x1080 overlay
		auto *layerStrip = new QFrame(modPage);
		layerStrip->setObjectName("modCard");
		auto *lLay = new QVBoxLayout(layerStrip);
		lLay->setContentsMargins(12, 10, 12, 10);
		lLay->setSpacing(8);

		auto *lTitle = new QLabel("Capas visibles en el overlay completo (1920×1080)", layerStrip);
		lTitle->setObjectName("dockTitle");
		lLay->addWidget(lTitle);

		auto *chkGrid = new QGridLayout();
		chkGrid->setSpacing(6);
		QVector<QPair<QString, QCheckBox *>> layerChecks;
		for (int i = 0; i < 6; ++i) {
			auto *cb = new QCheckBox(QString::fromUtf8(kComps[i].label), layerStrip);
			cb->setChecked(true);
			chkGrid->addWidget(cb, i / 3, i % 3);
			layerChecks.push_back({QString::fromUtf8(kComps[i].widgetId), cb});
		}
		lLay->addLayout(chkGrid);

		auto *fullRow = new QHBoxLayout();
		auto *injectFullBtn = new QPushButton("Enviar overlay completo con estas capas a OBS", layerStrip);
		injectFullBtn->setObjectName("btnAccent");
		injectFullBtn->setMinimumHeight(32);
		connect(injectFullBtn, &QPushButton::clicked, &dlg, [&, layerChecks]() {
			QStringList hidden;
			for (const auto &pair : layerChecks) {
				if (!pair.second->isChecked()) hidden.push_back(pair.first);
			}
			const QString url = buildOverlayUrl(relPath, {}, hidden);
			QString err;
			const int w = isVert ? 1080 : 1920;
			const int h = isVert ? 1920 : 1080;
			if (SceneInjector::injectBrowserSource(QStringLiteral("%1 (Personalizado)").arg(overlayName), url,
							       w, h, 60, false, &err)) {
				showMsg(QStringLiteral("✓ Overlay completo enviado a OBS (%1 capas ocultas)").arg(hidden.size()));
			} else {
				showMsg(err, true);
			}
		});
		fullRow->addWidget(injectFullBtn);
		lLay->addLayout(fullRow);
		mLay->addWidget(layerStrip);

		// 6 individual separable component cards (2 columns)
		auto *sepTitle = new QLabel("Componentes individuales (añade cada uno por separado en OBS)", modPage);
		sepTitle->setObjectName("dockTitle");
		mLay->addWidget(sepTitle);

		auto *compGrid = new QGridLayout();
		compGrid->setSpacing(8);
		compGrid->setColumnStretch(0, 1);
		compGrid->setColumnStretch(1, 1);

		for (int i = 0; i < 6; ++i) {
			const auto &c = kComps[i];
			auto *card = new QFrame(modPage);
			card->setObjectName("modCard");
			auto *cLay = new QVBoxLayout(card);
			cLay->setContentsMargins(10, 9, 10, 9);
			cLay->setSpacing(6);

			auto *hdr = new QHBoxLayout();
			auto *lbl = new QLabel(QString::fromUtf8(c.label), card);
			lbl->setObjectName("dockTitle");
			lbl->setWordWrap(true);
			hdr->addWidget(lbl, 1);

			auto *dim = new QLabel(QStringLiteral("%1×%2").arg(c.width).arg(c.height), card);
			dim->setObjectName("pillWarn");
			hdr->addWidget(dim);
			cLay->addLayout(hdr);

			auto *desc = new QLabel(QString::fromUtf8(c.desc), card);
			desc->setObjectName("mutedText");
			desc->setWordWrap(true);
			cLay->addWidget(desc);

			const QString compUrl = buildOverlayUrl(relPath, QString::fromUtf8(c.widgetId));
			const QString srcName = QStringLiteral("%1 · %2").arg(overlayName, QString::fromUtf8(c.label));

			auto *btns = new QHBoxLayout();
			btns->setSpacing(5);

			auto *sendBtn = new QPushButton("Enviar a OBS", card);
			sendBtn->setObjectName("btnAccent");
			connect(sendBtn, &QPushButton::clicked, &dlg, [&, srcName, compUrl, w = c.width, h = c.height]() {
				QString err;
				if (SceneInjector::injectBrowserSource(srcName, compUrl, w, h, 60, false, &err)) {
					showMsg(QStringLiteral("✓ '%1' enviado a la escena activa (%2×%3)").arg(srcName).arg(w).arg(h));
				} else {
					showMsg(err, true);
				}
			});
			btns->addWidget(sendBtn, 1);

			auto *copyBtn = new QPushButton("Copiar URL", card);
			copyBtn->setObjectName("btnQuiet");
			connect(copyBtn, &QPushButton::clicked, &dlg, [&, compUrl]() {
				if (QClipboard *cb = QApplication::clipboard()) cb->setText(compUrl);
				showMsg("URL del componente copiada al portapapeles");
			});
			btns->addWidget(copyBtn);

			auto *prevBtn = new QPushButton("Ver", card);
			prevBtn->setObjectName("btnQuiet");
			connect(prevBtn, &QPushButton::clicked, &dlg, [compUrl]() { QDesktopServices::openUrl(QUrl(compUrl)); });
			btns->addWidget(prevBtn);

			cLay->addLayout(btns);
			compGrid->addWidget(card, i / 2, i % 2);
		}
		mLay->addLayout(compGrid);
		mLay->addStretch(1);

		modScroll->setWidget(modPage);
		tabs->addTab(modScroll, "Separar Componentes (6)");
	}

	// ── TAB 2: DATOS PERSONALIZADOS (WoW Forever & Fortnite) ──
	{
		auto *dataScroll = new QScrollArea(tabs);
		dataScroll->setWidgetResizable(true);
		dataScroll->setFrameShape(QFrame::NoFrame);
		auto *dataPage = new QWidget(dataScroll);
		dataPage->setProperty("durianRoot", true);
		auto *dLay = new QVBoxLayout(dataPage);
		dLay->setContentsMargins(6, 8, 8, 8);
		dLay->setSpacing(10);

		// WoW Forever config card
		auto *wowCard = new QFrame(dataPage);
		wowCard->setObjectName("modCard");
		auto *wLay = new QVBoxLayout(wowCard);
		wLay->setContentsMargins(12, 10, 12, 10);
		wLay->setSpacing(7);

		auto *wTitle = new QLabel("World of Warcraft (WoW Forever / Horda / Alianza)", wowCard);
		wTitle->setObjectName("dockTitle");
		wLay->addWidget(wTitle);

		auto *wModeRow = new QHBoxLayout();
		auto *wModeCombo = new QComboBox(wowCard);
		wModeCombo->addItem("Datos manuales personalizados", "manual");
		wModeCombo->addItem("Sincronizar con Raider.IO (Retail)", "raiderio");
		wModeCombo->addItem("Blizzard API Oficial (Battle.net)", "blizzard");
		wModeRow->addWidget(wModeCombo, 1);

		auto *wEdCombo = new QComboBox(wowCard);
		wEdCombo->addItem("WoW Forever", "forever");
		wEdCombo->addItem("Classic Era", "classic-era");
		wEdCombo->addItem("Classic", "classic");
		wEdCombo->addItem("Retail", "retail");
		wEdCombo->setFixedWidth(112);
		wModeRow->addWidget(wEdCombo);

		auto *wRegionCombo = new QComboBox(wowCard);
		for (const char *r : {"eu", "us", "kr", "tw"}) wRegionCombo->addItem(QString::fromLatin1(r).toUpper(), r);
		wRegionCombo->setFixedWidth(64);
		wModeRow->addWidget(wRegionCombo);
		wLay->addLayout(wModeRow);

		// Blizzard Battle.net automatic OAuth & Character Picker assistant
		auto *wBnetBox = new QFrame(wowCard);
		wBnetBox->setObjectName("modCard");
		auto *wBnetLay = new QVBoxLayout(wBnetBox);
		wBnetLay->setContentsMargins(10, 8, 10, 8);
		wBnetLay->setSpacing(6);

		auto *bnetHelp = new QLabel(
			"Conexión automática Battle.net (OAuth wow.profile): 1) Añade esta Redirect URI en tu app de develop.battle.net · 2) Introduce Client ID y Secret · 3) Pulsa Conectar para listar todos tus personajes de WoW Forever / Classic / Retail.",
			wBnetBox);
		bnetHelp->setObjectName("dimLabel");
		bnetHelp->setWordWrap(true);
		wBnetLay->addWidget(bnetHelp);

		auto *uriRow = new QHBoxLayout();
		auto *wRedirectEdit = new QLineEdit(QStringLiteral("http://localhost:3000/wow/blizzard/callback"), wBnetBox);
		wRedirectEdit->setReadOnly(true);
		auto *copyUriBtn = new QPushButton("Copiar URI", wBnetBox);
		copyUriBtn->setObjectName("btnQuiet");
		connect(copyUriBtn, &QPushButton::clicked, &dlg, [&, wRedirectEdit]() {
			if (auto *cb = QApplication::clipboard()) cb->setText(wRedirectEdit->text());
			showMsg("✓ Redirect URI copiada al portapapeles");
		});
		auto *portalBtn = new QPushButton("Abrir Portal Battle.net", wBnetBox);
		portalBtn->setObjectName("btnQuiet");
		connect(portalBtn, &QPushButton::clicked, &dlg, []() {
			QDesktopServices::openUrl(QUrl(QStringLiteral("https://develop.battle.net/access/clients")));
		});
		uriRow->addWidget(wRedirectEdit, 1);
		uriRow->addWidget(copyUriBtn);
		uriRow->addWidget(portalBtn);
		wBnetLay->addLayout(uriRow);

		auto *credRow = new QHBoxLayout();
		auto *wBnetIdEdit = new QLineEdit(wBnetBox);
		wBnetIdEdit->setPlaceholderText("Blizzard Client ID");
		auto *wBnetSecEdit = new QLineEdit(wBnetBox);
		wBnetSecEdit->setEchoMode(QLineEdit::Password);
		wBnetSecEdit->setPlaceholderText("Blizzard Client Secret (opcional si ya guardado)");
		credRow->addWidget(wBnetIdEdit, 1);
		credRow->addWidget(wBnetSecEdit, 1);
		wBnetLay->addLayout(credRow);

		auto *bnetActRow = new QHBoxLayout();
		auto *wConnectBnetBtn = new QPushButton("Conectar Battle.net (Auto-detectar personajes)", wBnetBox);
		wConnectBnetBtn->setObjectName("btnAccent");
		auto *wLoadCharsBtn = new QPushButton("↻ Cargar mis personajes", wBnetBox);
		wLoadCharsBtn->setObjectName("btnQuiet");
		bnetActRow->addWidget(wConnectBnetBtn, 1);
		bnetActRow->addWidget(wLoadCharsBtn);
		wBnetLay->addLayout(bnetActRow);

		auto *wCharsCombo = new QComboBox(wBnetBox);
		wCharsCombo->addItem("— Conecta Battle.net para elegir tu personaje en 1 clic —");
		wBnetLay->addWidget(wCharsCombo);

		auto *wBnetStatus = new QLabel("Estado Battle.net: sin conectar (puedes usar también Reino + Personaje manual)", wBnetBox);
		wBnetStatus->setObjectName("dimLabel");
		wBnetStatus->setWordWrap(true);
		wBnetLay->addWidget(wBnetStatus);

		wBnetBox->hide();
		wLay->addWidget(wBnetBox);

		auto *wCharRow = new QHBoxLayout();
		auto *wRealmCombo = new QComboBox(wowCard);
		wRealmCombo->setEditable(true);
		if (wRealmCombo->lineEdit())
			wRealmCombo->lineEdit()->setPlaceholderText("Reino (ej: Firemaw, Sanguino…)");
		auto *wCharEdit = new QLineEdit(wowCard);
		wCharEdit->setPlaceholderText("Personaje (ej: Arthas)");
		wCharRow->addWidget(wRealmCombo, 1);
		wCharRow->addWidget(wCharEdit, 1);
		wLay->addLayout(wCharRow);

		auto *wHdrRow = new QHBoxLayout();
		auto *wPanelTitleEdit = new QLineEdit(wowCard);
		wPanelTitleEdit->setPlaceholderText("Título del panel (ej: Crónicas de Azeroth)");
		auto *wBadgeEdit = new QLineEdit(wowCard);
		wBadgeEdit->setPlaceholderText("Badge (ej: FOREVER)");
		wBadgeEdit->setFixedWidth(130);
		wHdrRow->addWidget(wPanelTitleEdit, 1);
		wHdrRow->addWidget(wBadgeEdit);
		wLay->addLayout(wHdrRow);

		QVector<QPair<QLineEdit *, QLineEdit *>> wRows;
		const QStringList defLabels = {"Nivel de Objeto (iLvl)", "Piedra Angular M+", "Índice Mítico (RIO)", "Progreso de Banda"};
		const QStringList defVals = {"639 Mythic", "+16 En Tiempo", "3,480", "8/8 Mítico"};
		for (int i = 0; i < 4; ++i) {
			auto *rr = new QHBoxLayout();
			auto *le = new QLineEdit(defLabels[i], wowCard);
			auto *ve = new QLineEdit(defVals[i], wowCard);
			rr->addWidget(le, 1);
			rr->addWidget(ve, 1);
			wLay->addLayout(rr);
			wRows.push_back({le, ve});
		}

		// Helper: load user's Battle.net characters across Forever / Classic / Retail
		auto *oauthPollTimer = new QTimer(&dlg);
		oauthPollTimer->setInterval(2500);
		oauthPollTimer->setProperty("ticks", 0);

		auto loadBnetRealms = [&, wRegionCombo, wEdCombo, wRealmCombo]() {
			if (!m_api || !m_api->isEngineReady()) return;
			const QString reg = wRegionCombo->currentData().toString();
			const QString ed = wEdCombo->currentData().toString();
			QNetworkReply *rr = m_api->get(QStringLiteral("/wow/blizzard/realms?region=%1&edition=%2").arg(reg, ed));
			connect(rr, &QNetworkReply::finished, &dlg, [rr, wRealmCombo]() {
				if (rr->error() == QNetworkReply::NoError) {
					const QJsonObject o = QJsonDocument::fromJson(rr->readAll()).object();
					const QJsonArray realms = o.value("realms").toArray();
					if (!realms.isEmpty()) {
						const QString current = wRealmCombo->currentText();
						wRealmCombo->blockSignals(true);
						wRealmCombo->clear();
						for (const auto &v : realms) {
							const QJsonObject ro = v.toObject();
							wRealmCombo->addItem(ro.value("name").toString(), ro.value("slug").toString());
						}
						if (!current.isEmpty()) wRealmCombo->setEditText(current);
						wRealmCombo->blockSignals(false);
					}
				}
				rr->deleteLater();
			});
		};

		auto loadBnetCharacters = [&, wRegionCombo, wCharsCombo, wBnetStatus, oauthPollTimer](bool silent) {
			if (!m_api || !m_api->isEngineReady()) return;
			const QString reg = wRegionCombo->currentData().toString();
			QNetworkReply *cr = m_api->get(QStringLiteral("/wow/blizzard/characters?region=%1").arg(reg));
			connect(cr, &QNetworkReply::finished, &dlg, [&, cr, wCharsCombo, wBnetStatus, oauthPollTimer, silent]() {
				const QByteArray raw = cr->readAll();
				const bool ok = (cr->error() == QNetworkReply::NoError);
				cr->deleteLater();
				if (!ok) {
					if (!silent) {
						const QString err = QJsonDocument::fromJson(raw).object().value("error").toString();
						wBnetStatus->setText(err.isEmpty() ? "Conecta tu cuenta Battle.net primero." : err);
					}
					return;
				}
				oauthPollTimer->stop();
				const QJsonObject o = QJsonDocument::fromJson(raw).object();
				const QJsonArray chars = o.value("characters").toArray();
				wCharsCombo->blockSignals(true);
				wCharsCombo->clear();
				if (chars.isEmpty()) {
					wCharsCombo->addItem("No se encontraron personajes en esta región");
					wBnetStatus->setText("✓ Battle.net conectado · No hay personajes en la región seleccionada (prueba cambiar EU/US).");
				} else {
					wCharsCombo->addItem(QStringLiteral("— Elige entre tus %1 personajes detectados —").arg(chars.size()));
					for (const auto &v : chars) {
						const QJsonObject c = v.toObject();
						const QString name = c.value("name").toString();
						const int lvl = c.value("level").toInt();
						const QString cls = c.value("className").toString();
						const QString rName = c.value("realmName").toString();
						const QString edLbl = c.value("editionLabel").toString();
						const QString label = QStringLiteral("%1 · Nv.%2 %3 · %4 (%5)")
							.arg(name).arg(lvl).arg(cls, rName, edLbl);
						QVariantMap meta;
						meta["name"] = name;
						meta["realmSlug"] = c.value("realmSlug").toString();
						meta["realmName"] = rName;
						meta["edition"] = c.value("edition").toString();
						meta["region"] = c.value("region").toString();
						wCharsCombo->addItem(label, meta);
					}
					wBnetStatus->setText(QStringLiteral("✓ Battle.net conectado · %1 personajes cargados. Selecciona uno arriba para aplicarlo al instante.").arg(chars.size()));
				}
				wCharsCombo->blockSignals(false);
			});
		};

		connect(oauthPollTimer, &QTimer::timeout, &dlg, [&, oauthPollTimer, loadBnetCharacters]() {
			const int ticks = oauthPollTimer->property("ticks").toInt() + 1;
			oauthPollTimer->setProperty("ticks", ticks);
			if (ticks > 45) {
				oauthPollTimer->stop();
				return;
			}
			loadBnetCharacters(true);
		});

		connect(wModeCombo, &QComboBox::currentIndexChanged, &dlg, [wModeCombo, wEdCombo, wBnetBox, loadBnetRealms]() {
			const bool isBnet = wModeCombo->currentData().toString() == "blizzard";
			wBnetBox->setVisible(isBnet);
			wEdCombo->setVisible(isBnet);
			if (isBnet) loadBnetRealms();
		});
		wEdCombo->hide();

		connect(wRegionCombo, &QComboBox::currentIndexChanged, &dlg, [wModeCombo, loadBnetRealms, loadBnetCharacters]() {
			if (wModeCombo->currentData().toString() == "blizzard") {
				loadBnetRealms();
				loadBnetCharacters(true);
			}
		});
		connect(wEdCombo, &QComboBox::currentIndexChanged, &dlg, [wModeCombo, loadBnetRealms]() {
			if (wModeCombo->currentData().toString() == "blizzard") loadBnetRealms();
		});

		auto saveWowConfig = [&, wModeCombo, wEdCombo, wRegionCombo, wBnetIdEdit, wBnetSecEdit, wRealmCombo, wCharEdit, wPanelTitleEdit, wBadgeEdit, wRows, wBnetStatus]() {
			if (!m_api || !m_api->isEngineReady()) {
				showMsg("Motor local no disponible", true);
				return;
			}
			static constexpr const char *kTones[4] = {"gold", "arcane", "gold", "emerald"};
			QJsonArray rowsArr;
			for (int i = 0; i < wRows.size(); ++i) {
				rowsArr.push_back(QJsonObject{
					{"label", wRows[i].first->text().trimmed()},
					{"value", wRows[i].second->text().trimmed()},
					{"tone", QString::fromLatin1(kTones[i % 4])},
				});
			}
			QString realmVal = wRealmCombo->currentText().trimmed();
			const int rIdx = wRealmCombo->findText(realmVal);
			if (rIdx >= 0 && !wRealmCombo->itemData(rIdx).toString().isEmpty()) {
				realmVal = wRealmCombo->itemData(rIdx).toString();
			}
			QJsonObject body{
				{"mode", wModeCombo->currentData().toString()},
				{"region", wRegionCombo->currentData().toString()},
				{"blizzardEdition", wEdCombo->currentData().toString()},
				{"blizzardClientId", wBnetIdEdit->text().trimmed()},
				{"realm", realmVal},
				{"character", wCharEdit->text().trimmed()},
				{"panelTitle", wPanelTitleEdit->text().trimmed()},
				{"panelBadge", wBadgeEdit->text().trimmed()},
				{"customRows", rowsArr},
			};
			if (!wBnetSecEdit->text().trimmed().isEmpty()) {
				body["blizzardClientSecret"] = wBnetSecEdit->text().trimmed();
			}
			QNetworkReply *r = m_api->putJson(QStringLiteral("/wow/config"), body);
			connect(r, &QNetworkReply::finished, &dlg, [&, r, wBnetSecEdit, wBnetStatus]() {
				const QByteArray raw = r->readAll();
				const bool ok = (r->error() == QNetworkReply::NoError);
				r->deleteLater();
				if (ok) {
					wBnetSecEdit->clear();
					const QJsonObject resp = QJsonDocument::fromJson(raw).object();
					const QJsonObject stats = resp.value("stats").toObject();
					const QString statErr = stats.value("error").toString();
					if (!statErr.isEmpty()) {
						wBnetStatus->setText(QStringLiteral("Aviso API: %1").arg(statErr));
						showMsg(QStringLiteral("Guardado (aviso API WoW: %1)").arg(statErr), true);
					} else {
						const QJsonObject ch = stats.value("character").toObject();
						if (!ch.value("name").toString().isEmpty()) {
							wBnetStatus->setText(QStringLiteral("✓ Cargado en vivo: %1 (%2 · %3)")
								.arg(ch.value("name").toString(), ch.value("realm").toString(), stats.value("panelBadge").toString()));
						}
						showMsg("✓ Datos de WoW guardados y actualizados en vivo en tus overlays");
					}
				} else {
					showMsg("Error guardando datos de WoW", true);
				}
			});
		};

		// 1-click auto-fill + live apply when user picks a character from their Battle.net account
		connect(wCharsCombo, &QComboBox::currentIndexChanged, &dlg, [wCharsCombo, wRealmCombo, wCharEdit, wEdCombo, wRegionCombo, saveWowConfig](int idx) {
			if (idx <= 0) return;
			const QVariantMap meta = wCharsCombo->itemData(idx).toMap();
			if (meta.isEmpty()) return;
			const QString name = meta.value("name").toString();
			const QString rName = meta.value("realmName").toString();
			const QString rSlug = meta.value("realmSlug").toString();
			const QString ed = meta.value("edition").toString();
			const QString reg = meta.value("region").toString();
			wCharEdit->setText(name);
			wRealmCombo->blockSignals(true);
			const int found = wRealmCombo->findData(rSlug);
			if (found >= 0) wRealmCombo->setCurrentIndex(found);
			else wRealmCombo->setEditText(rName.isEmpty() ? rSlug : rName);
			wRealmCombo->blockSignals(false);
			const int ei = wEdCombo->findData(ed);
			if (ei >= 0) {
				wEdCombo->blockSignals(true);
				wEdCombo->setCurrentIndex(ei);
				wEdCombo->blockSignals(false);
			}
			const int ri = wRegionCombo->findData(reg);
			if (ri >= 0) {
				wRegionCombo->blockSignals(true);
				wRegionCombo->setCurrentIndex(ri);
				wRegionCombo->blockSignals(false);
			}
			saveWowConfig();
		});

		connect(wLoadCharsBtn, &QPushButton::clicked, &dlg, [loadBnetCharacters, loadBnetRealms]() {
			loadBnetRealms();
			loadBnetCharacters(false);
		});

		connect(wConnectBnetBtn, &QPushButton::clicked, &dlg, [&, wBnetIdEdit, wBnetSecEdit, wRegionCombo, wBnetStatus, oauthPollTimer]() {
			if (!m_api || !m_api->isEngineReady()) {
				showMsg("Motor local no disponible", true);
				return;
			}
			QJsonObject credBody{
				{"mode", "blizzard"},
				{"region", wRegionCombo->currentData().toString()},
				{"blizzardClientId", wBnetIdEdit->text().trimmed()},
			};
			if (!wBnetSecEdit->text().trimmed().isEmpty()) {
				credBody["blizzardClientSecret"] = wBnetSecEdit->text().trimmed();
			}
			QNetworkReply *sr = m_api->putJson(QStringLiteral("/wow/config"), credBody);
			connect(sr, &QNetworkReply::finished, &dlg, [&, sr, wRegionCombo, wBnetStatus, oauthPollTimer]() {
				sr->deleteLater();
				const QString reg = wRegionCombo->currentData().toString();
				QNetworkReply *ar = m_api->get(QStringLiteral("/wow/blizzard/auth-url?region=%1").arg(reg));
				connect(ar, &QNetworkReply::finished, &dlg, [&, ar, wBnetStatus, oauthPollTimer]() {
					const QByteArray raw = ar->readAll();
					const bool ok = (ar->error() == QNetworkReply::NoError);
					ar->deleteLater();
					const QJsonObject o = QJsonDocument::fromJson(raw).object();
					if (!ok || o.value("url").toString().isEmpty()) {
						const QString err = o.value("error").toString("Introduce primero tu Client ID y Client Secret.");
						wBnetStatus->setText(err);
						showMsg(err, true);
						return;
					}
					QDesktopServices::openUrl(QUrl(o.value("url").toString()));
					wBnetStatus->setText("Esperando autorización en el navegador… En cuanto aceptes, tus personajes aparecerán aquí automáticamente.");
					oauthPollTimer->setProperty("ticks", 0);
					oauthPollTimer->start();
				});
			});
		});

		auto *saveWowBtn = new QPushButton("Guardar y aplicar datos de WoW en Overlays", wowCard);
		saveWowBtn->setObjectName("btnAccent");
		connect(saveWowBtn, &QPushButton::clicked, &dlg, saveWowConfig);
		wLay->addWidget(saveWowBtn);
		dLay->addWidget(wowCard);

		// Fortnite config card
		auto *fnCard = new QFrame(dataPage);
		fnCard->setObjectName("modCard");
		auto *fnLay = new QVBoxLayout(fnCard);
		fnLay->setContentsMargins(12, 10, 12, 10);
		fnLay->setSpacing(7);

		auto *fnTitle = new QLabel("Fortnite HUD API", fnCard);
		fnTitle->setObjectName("dockTitle");
		fnLay->addWidget(fnTitle);

		auto *fnRow1 = new QHBoxLayout();
		auto *fnEpicEdit = new QLineEdit(fnCard);
		fnEpicEdit->setPlaceholderText("Usuario Epic Games");
		auto *fnModeCombo = new QComboBox(fnCard);
		for (const char *m : {"overall", "solo", "duo", "squad"}) fnModeCombo->addItem(m, m);
		auto *fnLayoutCombo = new QComboBox(fnCard);
		fnLayoutCombo->addItem("Stats", "stats");
		fnLayoutCombo->addItem("Minimal", "minimal");
		fnRow1->addWidget(fnEpicEdit, 1);
		fnRow1->addWidget(fnModeCombo);
		fnRow1->addWidget(fnLayoutCombo);
		fnLay->addLayout(fnRow1);

		auto *fnKeyEdit = new QLineEdit(fnCard);
		fnKeyEdit->setEchoMode(QLineEdit::Password);
		fnKeyEdit->setPlaceholderText("Fortnite-API Key (opcional si ya está guardada)");
		fnLay->addWidget(fnKeyEdit);

		auto *saveFnBtn = new QPushButton("Guardar datos de Fortnite en Overlays", fnCard);
		saveFnBtn->setObjectName("btnAccent");
		connect(saveFnBtn, &QPushButton::clicked, &dlg, [&, fnEpicEdit, fnModeCombo, fnLayoutCombo, fnKeyEdit]() {
			if (!m_api || !m_api->isEngineReady()) {
				showMsg("Motor local no disponible", true);
				return;
			}
			QJsonObject body{
				{"epicUsername", fnEpicEdit->text().trimmed()},
				{"statsMode", fnModeCombo->currentData().toString()},
				{"layout", fnLayoutCombo->currentData().toString()},
			};
			if (!fnKeyEdit->text().trimmed().isEmpty()) {
				body["apiKey"] = fnKeyEdit->text().trimmed();
			}
			QNetworkReply *r = m_api->putJson(QStringLiteral("/fortnite/config"), body);
			connect(r, &QNetworkReply::finished, &dlg, [&, r]() {
				const QByteArray raw = r->readAll();
				const bool ok = (r->error() == QNetworkReply::NoError);
				r->deleteLater();
				if (ok) {
					const QJsonObject resp = QJsonDocument::fromJson(raw).object();
					const QString statErr = resp.value("statsError").toString();
					if (!statErr.isEmpty()) {
						showMsg(QStringLiteral("Guardado (aviso Fortnite API: %1)").arg(statErr), true);
					} else {
						showMsg("✓ Datos de Fortnite guardados y actualizados en vivo en tus overlays");
					}
				} else {
					showMsg("Error guardando datos de Fortnite", true);
				}
			});
		});
		fnLay->addWidget(saveFnBtn);
		dLay->addWidget(fnCard);

		// Radio en Directo config card (Emisora, Programa, Locutor, Spotify Auto / Manual)
		auto *radCard = new QFrame(dataPage);
		radCard->setObjectName("modCard");
		auto *radLay = new QVBoxLayout(radCard);
		radLay->setContentsMargins(12, 10, 12, 10);
		radLay->setSpacing(7);

		auto *radTitle = new QLabel("Radio en Directo (Programa · Locutor · Spotify)", radCard);
		radTitle->setObjectName("dockTitle");
		radLay->addWidget(radTitle);

		auto *radRow1 = new QHBoxLayout();
		auto *rStationEdit = new QLineEdit(radCard);
		rStationEdit->setPlaceholderText("Emisora (ej: DURIAN FM)");
		auto *rFreqEdit = new QLineEdit(radCard);
		rFreqEdit->setPlaceholderText("Frecuencia (ej: 104.7)");
		rFreqEdit->setFixedWidth(130);
		radRow1->addWidget(rStationEdit, 1);
		radRow1->addWidget(rFreqEdit);
		radLay->addLayout(radRow1);

		auto *radRow2 = new QHBoxLayout();
		auto *rShowEdit = new QLineEdit(radCard);
		rShowEdit->setPlaceholderText("Nombre del programa (ej: Noches de Estudio)");
		auto *rHostEdit = new QLineEdit(radCard);
		rHostEdit->setPlaceholderText("Nombre del locutor (ej: Juan)");
		radRow2->addWidget(rShowEdit, 1);
		radRow2->addWidget(rHostEdit, 1);
		radLay->addLayout(radRow2);

		auto *rTaglineEdit = new QLineEdit(radCard);
		rTaglineEdit->setPlaceholderText("Eslogan / subtítulo (ej: Música, charla y directo sin cortes)");
		radLay->addWidget(rTaglineEdit);

		auto *radModeRow = new QHBoxLayout();
		auto *rModeCombo = new QComboBox(radCard);
		rModeCombo->addItem("Spotify Automático (detecta canción + carátula)", "auto-spotify");
		rModeCombo->addItem("Canción Manual (escribir abajo)", "manual");
		radModeRow->addWidget(rModeCombo, 1);
		radLay->addLayout(radModeRow);

		auto *radTrackRow = new QHBoxLayout();
		auto *rTrackEdit = new QLineEdit(radCard);
		rTrackEdit->setPlaceholderText("Canción manual / fallback");
		auto *rArtistEdit = new QLineEdit(radCard);
		rArtistEdit->setPlaceholderText("Artista manual / fallback");
		radTrackRow->addWidget(rTrackEdit, 1);
		radTrackRow->addWidget(rArtistEdit, 1);
		radLay->addLayout(radTrackRow);

		auto *saveRadBtn = new QPushButton("Guardar datos de Radio en Overlays", radCard);
		saveRadBtn->setObjectName("btnAccent");
		connect(saveRadBtn, &QPushButton::clicked, &dlg, [&, rStationEdit, rFreqEdit, rShowEdit, rHostEdit, rTaglineEdit, rModeCombo, rTrackEdit, rArtistEdit]() {
			if (!m_api || !m_api->isEngineReady()) {
				showMsg("Motor local no disponible", true);
				return;
			}
			QJsonObject body{
				{"stationName", rStationEdit->text().trimmed()},
				{"frequency", rFreqEdit->text().trimmed()},
				{"showName", rShowEdit->text().trimmed()},
				{"hostName", rHostEdit->text().trimmed()},
				{"tagline", rTaglineEdit->text().trimmed()},
				{"mode", rModeCombo->currentData().toString()},
				{"manualTrack", rTrackEdit->text().trimmed()},
				{"manualArtist", rArtistEdit->text().trimmed()},
			};
			QNetworkReply *r = m_api->putJson(QStringLiteral("/radio/config"), body);
			connect(r, &QNetworkReply::finished, &dlg, [&, r]() {
				const bool ok = (r->error() == QNetworkReply::NoError);
				r->deleteLater();
				if (ok) {
					showMsg("✓ Datos de Radio actualizados en vivo en tus overlays");
				} else {
					showMsg("Error guardando datos de Radio", true);
				}
			});
		});
		radLay->addWidget(saveRadBtn);
		dLay->addWidget(radCard);
		dLay->addStretch(1);

		// Load current WoW & Fortnite configs live from durian-engine
		if (m_api && m_api->isEngineReady()) {
			QNetworkReply *wr = m_api->get(QStringLiteral("/wow/config"));
			connect(wr, &QNetworkReply::finished, &dlg, [wr, wModeCombo, wEdCombo, wRegionCombo, wBnetIdEdit, wBnetSecEdit, wBnetBox, wRedirectEdit, wBnetStatus, wRealmCombo, wCharEdit, wPanelTitleEdit, wBadgeEdit, wRows, loadBnetCharacters, loadBnetRealms]() {
				if (wr->error() == QNetworkReply::NoError) {
					const QJsonObject o = QJsonDocument::fromJson(wr->readAll()).object();
					const int mi = wModeCombo->findData(o.value("mode").toString("manual"));
					if (mi >= 0) wModeCombo->setCurrentIndex(mi);
					const int ei = wEdCombo->findData(o.value("blizzardEdition").toString("forever"));
					if (ei >= 0) wEdCombo->setCurrentIndex(ei);
					const int ri = wRegionCombo->findData(o.value("region").toString("eu"));
					if (ri >= 0) wRegionCombo->setCurrentIndex(ri);
					wBnetIdEdit->setText(o.value("blizzardClientId").toString());
					if (o.value("hasBlizzardSecret").toBool(false)) {
						wBnetSecEdit->setPlaceholderText("✓ Blizzard Client Secret guardado");
					}
					const QString redir = o.value("blizzardRedirectUri").toString();
					if (!redir.isEmpty()) wRedirectEdit->setText(redir);
					const bool isBnet = wModeCombo->currentData().toString() == "blizzard";
					wBnetBox->setVisible(isBnet);
					wEdCombo->setVisible(isBnet);
					wRealmCombo->setEditText(o.value("realm").toString());
					wCharEdit->setText(o.value("character").toString());
					wPanelTitleEdit->setText(o.value("panelTitle").toString());
					wBadgeEdit->setText(o.value("panelBadge").toString());
					const QJsonArray arr = o.value("customRows").toArray();
					for (int i = 0; i < arr.size() && i < wRows.size(); ++i) {
						const QJsonObject ro = arr[i].toObject();
						wRows[i].first->setText(ro.value("label").toString());
						wRows[i].second->setText(ro.value("value").toString());
					}
					if (isBnet) {
						loadBnetRealms();
						if (o.value("hasBlizzardUserToken").toBool(false)) {
							wBnetStatus->setText("✓ Battle.net conectado · Cargando tus personajes…");
							loadBnetCharacters(true);
						}
					}
				}
				wr->deleteLater();
			});

			QNetworkReply *fr = m_api->get(QStringLiteral("/fortnite/config"));
			connect(fr, &QNetworkReply::finished, &dlg, [fr, fnEpicEdit, fnModeCombo, fnLayoutCombo]() {
				if (fr->error() == QNetworkReply::NoError) {
					const QJsonObject o = QJsonDocument::fromJson(fr->readAll()).object();
					fnEpicEdit->setText(o.value("epicUsername").toString());
					const int mi = fnModeCombo->findData(o.value("statsMode").toString("overall"));
					if (mi >= 0) fnModeCombo->setCurrentIndex(mi);
					const int li = fnLayoutCombo->findData(o.value("layout").toString("stats"));
					if (li >= 0) fnLayoutCombo->setCurrentIndex(li);
				}
				fr->deleteLater();
			});

			QNetworkReply *rr = m_api->get(QStringLiteral("/radio/config"));
			connect(rr, &QNetworkReply::finished, &dlg, [rr, rStationEdit, rFreqEdit, rShowEdit, rHostEdit, rTaglineEdit, rModeCombo, rTrackEdit, rArtistEdit]() {
				if (rr->error() == QNetworkReply::NoError) {
					const QJsonObject o = QJsonDocument::fromJson(rr->readAll()).object();
					rStationEdit->setText(o.value("stationName").toString("DURIAN FM"));
					rFreqEdit->setText(o.value("frequency").toString("104.7"));
					rShowEdit->setText(o.value("showName").toString());
					rHostEdit->setText(o.value("hostName").toString());
					rTaglineEdit->setText(o.value("tagline").toString());
					const int mi = rModeCombo->findData(o.value("mode").toString("auto-spotify"));
					if (mi >= 0) rModeCombo->setCurrentIndex(mi);
					rTrackEdit->setText(o.value("manualTrack").toString());
					rArtistEdit->setText(o.value("manualArtist").toString());
				}
				rr->deleteLater();
			});
		}

		dataScroll->setWidget(dataPage);
		tabs->addTab(dataScroll, "Datos Personalizados (Radio / WoW / Fortnite)");
	}

	root->addWidget(tabs, 1);
	root->addWidget(statusLbl);

	auto *foot = new QHBoxLayout();
	foot->addStretch(1);
	auto *closeBtn = new QPushButton("Cerrar", &dlg);
	closeBtn->setObjectName("btnQuiet");
	connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
	foot->addWidget(closeBtn);
	root->addLayout(foot);

	dlg.exec();
}

void OverlaysDockWidget::injectCustomUrl()
{
	const QString url = m_customUrlEdit->text().trimmed();
	if (url.isEmpty()) {
		flashStatus("Introduce una URL válida", true);
		return;
	}
	const QString name = m_customNameEdit->text().trimmed().isEmpty() ? QStringLiteral("Durian Overlay")
									  : m_customNameEdit->text().trimmed();
	QString err;
	if (SceneInjector::injectBrowserSource(name, url, 1920, 1080, 60, false, &err)) {
		m_customUrlEdit->clear();
		flashStatus(QStringLiteral("Fuente añadida: %1").arg(name));
	} else {
		flashStatus(err, true);
	}
}

} // namespace durian
