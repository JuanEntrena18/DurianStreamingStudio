/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Visual Game Overlays Gallery
    Responsive visual card grid (QPainter mini-previews), Pack/Type/Orientation
    filters & 1-Click direct libobs Browser Source injection (auto 16:9 / 9:16)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "overlays-dock.hpp"
#include "durian-ui-kit.hpp"
#include "engine-manager.hpp"
#include "scene-injector.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QStyledItemDelegate>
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
		   low.contains("starting") || low.contains("despedida") || low.contains("ending") ||
		   low.contains("final") || low.contains("transition") || low == "start.html" ||
		   low.endsWith("-start.html")) {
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

OverlaysDockWidget::OverlaysDockWidget(EngineManager *engine, std::function<void()> onOpenWebGallery, QWidget *parent)
	: QWidget(parent),
	  m_engine(engine),
	  m_onOpenWebGallery(std::move(onOpenWebGallery))
{
	setProperty("durianRoot", true);
	setMinimumSize(280, 340);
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

	m_previewBtn = new QPushButton("Vista previa", footer);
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

QString OverlaysDockWidget::buildOverlayUrl(const QString &relPath) const
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	return QStringLiteral("%1/overlays/%2").arg(base, relPath);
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
	const bool valid = cur.isValid() && !cur.data(OverlayCatalogModel::RelPathRole).toString().isEmpty();
	m_injectBtn->setEnabled(valid);
	m_previewBtn->setEnabled(valid);

	if (valid) {
		const bool isVert = cur.data(OverlayCatalogModel::VerticalRole).toBool();
		const QString name = cur.data(OverlayCatalogModel::NameRole).toString();
		m_injectBtn->setText(
			QStringLiteral("Inyectar %1 (%2)").arg(name, isVert ? QStringLiteral("1080×1920") : QStringLiteral("1920×1080")));
	} else {
		m_injectBtn->setText("Selecciona un overlay (doble clic para añadir)");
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
