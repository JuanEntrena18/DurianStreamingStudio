/******************************************************************************
    Durian Streaming Studio — Interactive First-Run Onboarding & Setup Tutorial
    Guided setup for Twitch, YouTube, Durian Overlay & Native Docks Map
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "onboarding-dialog.hpp"
#include "durian-api-client.hpp"
#include "durian-config.hpp"
#include "durian-ui-kit.hpp"
#include "engine-manager.hpp"
#include "scene-injector.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSettings>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <memory>
#include <QVBoxLayout>

namespace durian {

namespace {

constexpr const char *kSettingsOrg = "CyberHauteCouture";
constexpr const char *kSettingsApp = "DurianStreamingStudio";
constexpr const char *kDontShowKey = "onboarding/dontShowOnStartup";
constexpr const char *kBuyMeACoffeeUrl = "https://buymeacoffee.com/jentrena";
constexpr const char *kPayPalUrl = "https://paypal.me/jentrena";
constexpr const char *kGitHubUrl = "https://github.com/JuanEntrena18/DurianStreamingStudio";

constexpr const char *kCoffeeSvg =
	"<path d='M18 8h1a4 4 0 0 1 0 8h-1' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>"
	"<path d='M2 8h16v9a4 4 0 0 1-4 4H6a4 4 0 0 1-4-4V8z' fill='none' stroke='currentColor' stroke-width='2' stroke-linejoin='round'/>"
	"<line x1='6' y1='2' x2='6' y2='5' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
	"<line x1='10' y1='2' x2='10' y2='5' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>"
	"<line x1='14' y1='2' x2='14' y2='5' stroke='currentColor' stroke-width='2' stroke-linecap='round'/>";

constexpr const char *kPayPalSvg =
	"<path d='M7.076 21.337H2.47a.641.641 0 0 1-.633-.74L4.944.901C5.026.382 5.474 0 5.998 0h7.46"
	"c2.57 0 4.578.543 5.69 1.81 1.01 1.15 1.304 2.42 1.012 4.287-.023.143-.047.288-.077.437"
	"-.983 5.05-4.349 6.797-8.647 6.797h-2.19c-.524 0-.968.382-1.05.9l-1.12 7.106z' fill='currentColor'/>";

QPixmap loadDonationQrPixmap(EngineManager *engine)
{
	if (!engine) return {};
	const QString distDir = engine->frontendDistDir();
	if (distDir.isEmpty()) return {};
	const QString qrPath = QDir(distDir).filePath(QStringLiteral("qr-code.png"));
	if (!QFileInfo::exists(qrPath)) return {};
	return QPixmap(qrPath);
}

// Crisp Durian OBS logo badge painted with studio ring
class DurianLogoBadge : public QWidget {
public:
	explicit DurianLogoBadge(int sizePx, QWidget *parent = nullptr) : QWidget(parent), m_size(sizePx)
	{
		setFixedSize(sizePx, sizePx);
		m_logo = QIcon(":/res/images/obs.png").pixmap(sizePx - 12, sizePx - 12);
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);

		const QRectF r = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
		QLinearGradient bg(r.topLeft(), r.bottomRight());
		bg.setColorAt(0.0, QColor("#1A261C"));
		bg.setColorAt(1.0, QColor("#14171D"));

		p.setBrush(bg);
		p.setPen(QPen(QColor("#D4A72C"), 1.5));
		p.drawRoundedRect(r, 14.0, 14.0);

		if (!m_logo.isNull()) {
			const int pad = 6;
			const QRect target(pad, pad, m_size - pad * 2, m_size - pad * 2);
			p.drawPixmap(target, m_logo);
		}
	}

private:
	int m_size = 56;
	QPixmap m_logo;
};

// Visual 16:9 broadcast stage preview showing how Durian Overlay layers on top of a scene
class OverlayPreviewWidget : public QWidget {
public:
	explicit OverlayPreviewWidget(QWidget *parent = nullptr) : QWidget(parent)
	{
		setFixedHeight(148);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);

		const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
		QLinearGradient bg(r.topLeft(), r.bottomRight());
		bg.setColorAt(0.0, QColor("#141720"));
		bg.setColorAt(1.0, QColor("#0E1016"));
		p.setBrush(bg);
		p.setPen(QPen(QColor("#262933"), 1.0));
		p.drawRoundedRect(r, 8.0, 8.0);

		// Subtle 16:9 inner safe-frame
		const QRectF stage = r.adjusted(12, 12, -12, -12);
		p.setPen(QPen(QColor(255, 255, 255, 18), 1.0, Qt::DashLine));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(stage, 4.0, 4.0);

		// Top-center alert banner mock
		const QRectF alertBox(stage.center().x() - 96, stage.top() + 8, 192, 30);
		p.setPen(QPen(QColor("#D4A72C"), 1.2));
		p.setBrush(QColor(24, 26, 32, 235));
		p.drawRoundedRect(alertBox, 5.0, 5.0);
		p.setPen(QColor("#D4A72C"));
		p.setFont(ui::uiFont(8, QFont::Bold));
		p.drawText(alertBox.adjusted(8, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, "NUEVA SUB  ·  Durian Overlay");

		// Bottom-left webcam frame mock
		const QRectF camBox(stage.left() + 10, stage.bottom() - 56, 86, 48);
		p.setPen(QPen(QColor("#2EB67D"), 1.2));
		p.setBrush(QColor(22, 28, 30, 220));
		p.drawRoundedRect(camBox, 5.0, 5.0);
		p.setPen(QColor("#8E94A3"));
		p.setFont(ui::uiFont(7, QFont::Medium));
		p.drawText(camBox, Qt::AlignCenter, "Tu cámara");

		// Right-side chat / widgets mock
		const QRectF chatBox(stage.right() - 102, stage.top() + 46, 92, 68);
		p.setPen(QPen(QColor("#4EA1F3"), 1.0));
		p.setBrush(QColor(18, 22, 30, 220));
		p.drawRoundedRect(chatBox, 5.0, 5.0);
		p.setPen(QColor("#A3B1C6"));
		p.drawText(chatBox.adjusted(6, 5, -6, -5), Qt::AlignTop | Qt::AlignLeft,
			   "Chat en vivo\nWidgets\nAlertas");

		// Center label
		p.setPen(QColor("#5C6374"));
		p.setFont(ui::uiFont(8, QFont::Medium));
		p.drawText(stage.adjusted(0, 20, 0, 0), Qt::AlignCenter, "Escena activa · 1920×1080 transparente");
	}
};

// Clickable, word-wrapping card with semantic SVG icon for Step 4 docks map (never clips text!)
class DockMapCard : public QFrame {
public:
	DockMapCard(const QString &title, const QString &desc, const QString &categoryTag, const char *svgIconPath,
		    std::function<void()> onClick, QWidget *parent = nullptr)
		: QFrame(parent),
		  m_onClick(std::move(onClick))
	{
		setObjectName("dockMapCard");
		setCursor(Qt::PointingHandCursor);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
		setStyleSheet(
			"QFrame#dockMapCard { background: #181C26; border: 1px solid #282E3E; border-radius: 7px; }"
			"QFrame#dockMapCard:hover { background: #1F2432; border-color: #E5B33A; }");

		auto *lay = new QVBoxLayout(this);
		lay->setContentsMargins(12, 10, 12, 10);
		lay->setSpacing(5);

		auto *topRow = new QHBoxLayout();
		topRow->setSpacing(7);

		if (svgIconPath) {
			auto *ic = new QLabel(this);
			ic->setPixmap(ui::svgIcon(svgIconPath, QColor("#E5B33A"), 15).pixmap(15, 15));
			ic->setStyleSheet("background: transparent; border: none;");
			ic->setFixedSize(16, 16);
			topRow->addWidget(ic, 0, Qt::AlignVCenter);
		}

		auto *titleLbl = new QLabel(title, this);
		titleLbl->setStyleSheet("color: #F3EFE6; font-size: 12px; font-weight: 700; background: transparent; border: none;");
		titleLbl->setWordWrap(true);
		topRow->addWidget(titleLbl, 1);

		auto *catLbl = new QLabel(categoryTag, this);
		catLbl->setStyleSheet(
			"color: #E5B33A; background: rgba(229,179,58,22); border: 1px solid rgba(229,179,58,68); "
			"border-radius: 4px; padding: 1px 7px; font-size: 10px; font-weight: 600;");
		catLbl->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		topRow->addWidget(catLbl, 0, Qt::AlignTop);
		lay->addLayout(topRow);

		auto *descLbl = new QLabel(desc, this);
		descLbl->setStyleSheet("color: #949CAE; font-size: 11px; background: transparent; border: none;");
		descLbl->setWordWrap(true);
		lay->addWidget(descLbl);
	}

protected:
	void mouseReleaseEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton && rect().contains(event->pos()) && m_onClick) {
			m_onClick();
		}
		QFrame::mouseReleaseEvent(event);
	}

private:
	std::function<void()> m_onClick;
};

// Responsive container that switches automatically between 2 columns and 1 column with zero clipping
class ResponsiveDocksGrid : public QWidget {
public:
	explicit ResponsiveDocksGrid(QWidget *parent = nullptr) : QWidget(parent)
	{
		setProperty("durianRoot", true);
		m_grid = new QGridLayout(this);
		m_grid->setContentsMargins(0, 2, 6, 4);
		m_grid->setSpacing(8);
	}

	void addCard(QWidget *card, const QString &category)
	{
		m_cards.push_back({card, category});
		reflow();
	}

	void setFilterCategory(const QString &cat)
	{
		m_filter = cat;
		reflow();
	}

protected:
	void resizeEvent(QResizeEvent *event) override
	{
		QWidget::resizeEvent(event);
		const int cols = (width() >= 470) ? 2 : 1;
		if (cols != m_cols) {
			m_cols = cols;
			reflow();
		}
	}

private:
	struct CardEntry {
		QWidget *widget = nullptr;
		QString category;
	};

	void reflow()
	{
		while (m_grid->count() > 0) {
			m_grid->takeAt(0);
		}
		m_grid->setColumnStretch(0, 1);
		m_grid->setColumnStretch(1, m_cols > 1 ? 1 : 0);

		int visIdx = 0;
		for (const auto &c : m_cards) {
			const bool show = m_filter.isEmpty() || c.category == m_filter;
			c.widget->setVisible(show);
			if (show) {
				m_grid->addWidget(c.widget, visIdx / m_cols, visIdx % m_cols);
				++visIdx;
			}
		}
		m_grid->setRowStretch((visIdx + m_cols - 1) / m_cols + 1, 1);
	}

	QGridLayout *m_grid = nullptr;
	QVector<CardEntry> m_cards;
	QString m_filter;
	int m_cols = 2;
};

} // namespace

bool OnboardingDialog::shouldShowOnStartup()
{
	QSettings s(kSettingsOrg, kSettingsApp);
	return !s.value(kDontShowKey, false).toBool();
}

void OnboardingDialog::setDontShowOnStartup(bool dontShow)
{
	QSettings s(kSettingsOrg, kSettingsApp);
	s.setValue(kDontShowKey, dontShow);
}

OnboardingDialog::OnboardingDialog(EngineManager *engine, DurianApiClient *api, Callbacks callbacks, QWidget *parent)
	: QDialog(parent),
	  m_engine(engine),
	  m_api(api),
	  m_callbacks(std::move(callbacks))
{
	setWindowTitle("Durian Streaming Studio — Tutorial interactivo");
	setWindowIcon(QIcon(":/res/images/obs.png"));
	setMinimumSize(680, 480);
	resize(880, 620);

	// Hallmark Studio Console palette: Warm Obsidian (#0E1015), Elevated Slate (#13161E / #181C26),
	// Warm Cream (#F3EFE6), Muted Slate (#949CAE), Burnished Amber (#E5B33A), Live Emerald (#2EB67D)
	setStyleSheet(
		ui::consoleBaseStyleSheet() +
		"QDialog { background: #0E1015; color: #F3EFE6; }"
		"QWidget#sidebar { background: #13161E; border-right: 1px solid #242936; }"
		"QWidget#footerBar { background: #13161E; border-top: 1px solid #242936; }"
		"QLabel#heroTitle { font-size: 20px; font-weight: 700; color: #F3EFE6; }"
		"QLabel#stepTitle { font-size: 18px; font-weight: 700; color: #F3EFE6; }"
		"QLabel#stepLead { font-size: 12px; color: #949CAE; }"
		"QLabel#brandTitle { font-size: 14px; font-weight: 700; color: #F3EFE6; }"
		"QLabel#brandVer { font-size: 11px; color: #E5B33A; font-weight: 600; }"
		"QPushButton#stepNav { background: transparent; color: #949CAE; border: 1px solid transparent; "
		"  border-radius: 6px; padding: 9px 11px; font-size: 12px; font-weight: 600; text-align: left; }"
		"QPushButton#stepNav:hover { background: #1A1F2B; color: #F3EFE6; }"
		"QPushButton#stepNavActive { background: #1C212E; color: #F3EFE6; border: 1px solid #E5B33A; "
		"  border-radius: 6px; padding: 9px 11px; font-size: 12px; font-weight: 700; text-align: left; }"
		"QPushButton#stepNavDone { background: rgba(46,182,125,18); color: #D8F5E8; border: 1px solid rgba(46,182,125,85); "
		"  border-radius: 6px; padding: 9px 11px; font-size: 12px; font-weight: 600; text-align: left; }"
		"QPushButton#btnTwitch { background: #2B1D52; border: 1px solid #8A5CF5; color: #FFFFFF; "
		"  font-weight: 700; padding: 8px 14px; border-radius: 5px; }"
		"QPushButton#btnTwitch:hover { background: #3A276E; }"
		"QPushButton#btnYouTube { background: #3B161B; border: 1px solid #E5484D; color: #FFFFFF; "
		"  font-weight: 700; padding: 8px 14px; border-radius: 5px; }"
		"QPushButton#btnYouTube:hover { background: #521E24; }"
		"QPushButton#btnKick { background: #123618; border: 1px solid #53FC18; color: #FFFFFF; "
		"  font-weight: 700; padding: 8px 14px; border-radius: 5px; }"
		"QPushButton#btnKick:hover { background: #1C5225; }"
		"QPushButton#btnBmc { background: #2E2510; border: 1px solid #E5B33A; color: #FDE68A; "
		"  font-weight: 700; padding: 7px 12px; border-radius: 5px; }"
		"QPushButton#btnBmc:hover { background: #423516; color: #FFFFFF; }"
		"QPushButton#btnPayPal { background: #11243B; border: 1px solid #3B8AE8; color: #DCEEFF; "
		"  font-weight: 700; padding: 7px 12px; border-radius: 5px; }"
		"QPushButton#btnPayPal:hover { background: #183454; color: #FFFFFF; }"
		"QFrame#infoStrip { background: #181C26; border: 1px solid #282E3E; border-radius: 7px; }"
		"QFrame#twitchStrip { background: #181C26; border: 1px solid #282E3E; border-left: 3px solid #9146FF; border-radius: 7px; }"
		"QFrame#youtubeStrip { background: #181C26; border: 1px solid #282E3E; border-left: 3px solid #FF3B3F; border-radius: 7px; }"
		"QFrame#kickStrip { background: #181C26; border: 1px solid #282E3E; border-left: 3px solid #53FC18; border-radius: 7px; }"
		"QFrame#donateStrip { background: #161A23; border: 1px solid #2E3446; border-radius: 7px; }"
		"QLabel#codeUrl { background: #0E1015; border: 1px solid #282E3E; border-radius: 4px; "
		"  padding: 5px 8px; color: #E5B33A; font-size: 11px; }"
		"QCheckBox { color: #C7CBD6; font-size: 12px; spacing: 8px; }");

	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	// Main split body: Left rail + Right interactive step stack
	auto *bodyRow = new QHBoxLayout();
	bodyRow->setContentsMargins(0, 0, 0, 0);
	bodyRow->setSpacing(0);

	bodyRow->addWidget(buildSidebar());

	auto *rightCol = new QWidget(this);
	auto *rightLay = new QVBoxLayout(rightCol);
	rightLay->setContentsMargins(24, 20, 24, 14);
	rightLay->setSpacing(10);

	m_stack = new QStackedWidget(rightCol);
	m_stack->addWidget(buildStepWelcome());
	m_stack->addWidget(buildStepAccounts());
	m_stack->addWidget(buildStepOverlay());
	m_stack->addWidget(buildStepDocksMap());
	m_stack->addWidget(buildStepReady());
	rightLay->addWidget(m_stack, 1);

	// Inline feedback strip
	m_feedbackLabel = new QLabel(rightCol);
	m_feedbackLabel->setAlignment(Qt::AlignCenter);
	m_feedbackLabel->setWordWrap(true);
	m_feedbackLabel->hide();
	rightLay->addWidget(m_feedbackLabel);

	bodyRow->addWidget(rightCol, 1);
	root->addLayout(bodyRow, 1);

	// Footer bar: "Don't show again" checkbox + Prev/Next navigation
	auto *footer = new QWidget(this);
	footer->setObjectName("footerBar");
	auto *footLay = new QHBoxLayout(footer);
	footLay->setContentsMargins(18, 12, 20, 12);
	footLay->setSpacing(10);

	m_dontShowCheck = new QCheckBox("No volver a mostrar este tutorial al iniciar", footer);
	m_dontShowCheck->setChecked(!shouldShowOnStartup());
	connect(m_dontShowCheck, &QCheckBox::toggled, this,
		[](bool checked) { setDontShowOnStartup(checked); });
	footLay->addWidget(m_dontShowCheck);

	footLay->addStretch(1);

	m_prevBtn = new QPushButton("Anterior", footer);
	m_prevBtn->setObjectName("btnQuiet");
	m_prevBtn->setMinimumWidth(96);
	connect(m_prevBtn, &QPushButton::clicked, this, [this]() { goToStep(m_currentStep - 1); });
	footLay->addWidget(m_prevBtn);

	m_nextBtn = new QPushButton("Siguiente", footer);
	m_nextBtn->setObjectName("btnAccent");
	m_nextBtn->setMinimumWidth(130);
	connect(m_nextBtn, &QPushButton::clicked, this, [this]() {
		if (m_currentStep >= 4) {
			setDontShowOnStartup(m_dontShowCheck->isChecked());
			accept();
		} else {
			goToStep(m_currentStep + 1);
		}
	});
	footLay->addWidget(m_nextBtn);

	root->addWidget(footer);

	m_feedbackTimer = new QTimer(this);
	m_feedbackTimer->setSingleShot(true);
	connect(m_feedbackTimer, &QTimer::timeout, m_feedbackLabel, &QWidget::hide);

	// Live OAuth & engine status polling while dialog is open
	m_authPollTimer = new QTimer(this);
	m_authPollTimer->setInterval(2500);
	connect(m_authPollTimer, &QTimer::timeout, this, &OnboardingDialog::pollAccountStatus);
	m_authPollTimer->start();

	m_twitchPollTimer = new QTimer(this);
	m_twitchPollTimer->setInterval(5000);
	connect(m_twitchPollTimer, &QTimer::timeout, this, &OnboardingDialog::pollTwitchDeviceLogin);

	if (m_engine) {
		connect(m_engine, &EngineManager::engineReady, this, [this](uint16_t) { pollAccountStatus(); });
	}

	goToStep(0);
	pollAccountStatus();
}

OnboardingDialog::~OnboardingDialog() = default;

QWidget *OnboardingDialog::buildSidebar()
{
	auto *rail = new QWidget(this);
	rail->setObjectName("sidebar");
	rail->setFixedWidth(226);

	auto *lay = new QVBoxLayout(rail);
	lay->setContentsMargins(16, 20, 16, 16);
	lay->setSpacing(10);

	// Durian OBS Brand Header
	auto *brandRow = new QHBoxLayout();
	brandRow->setSpacing(10);
	brandRow->addWidget(new DurianLogoBadge(50, rail));

	auto *brandText = new QVBoxLayout();
	brandText->setSpacing(2);
	auto *nameLbl = new QLabel("Durian OBS", rail);
	nameLbl->setObjectName("brandTitle");
	brandText->addWidget(nameLbl);

	auto *verLbl = new QLabel(QString("v%1").arg(kVersion), rail);
	verLbl->setObjectName("brandVer");
	brandText->addWidget(verLbl);
	brandRow->addLayout(brandText, 1);
	lay->addLayout(brandRow);

	auto *sep = new QFrame(rail);
	sep->setFrameShape(QFrame::HLine);
	sep->setStyleSheet("background: #262933; max-height: 1px; border: none;");
	lay->addWidget(sep);
	lay->addSpacing(4);

	static constexpr const char *kStepLabels[5] = {
		"Bienvenida",
		"Twitch, YT y Kick",
		"Overlay de Durian",
		"Mapa de paneles",
		"Chat y listo",
	};
	static constexpr const char *kStepIcons[5] = {
		ui::icons::kSpark,
		ui::icons::kBroadcast,
		ui::icons::kLayers,
		ui::icons::kGrid,
		ui::icons::kShield,
	};

	for (int i = 0; i < 5; ++i) {
		auto *btn = new QPushButton(QString::fromUtf8(kStepLabels[i]), rail);
		btn->setObjectName("stepNav");
		btn->setIcon(ui::svgIcon(kStepIcons[i], QColor("#949CAE"), 15));
		btn->setIconSize(QSize(15, 15));
		btn->setCursor(Qt::PointingHandCursor);
		connect(btn, &QPushButton::clicked, this, [this, i]() { goToStep(i); });
		m_stepButtons[i] = btn;
		m_stepDots[i] = nullptr;
		lay->addWidget(btn);
	}

	lay->addStretch(1);

	auto *tip = new QLabel("Puedes abrir esta guía cuando quieras en Herramientas → Durian: Tutorial interactivo.", rail);
	tip->setObjectName("mutedText");
	tip->setWordWrap(true);
	lay->addWidget(tip);

	return rail;
}

QWidget *OnboardingDialog::buildStepWelcome()
{
	auto *page = new QWidget(this);
	auto *lay = new QVBoxLayout(page);
	lay->setContentsMargins(0, 0, 0, 0);
	lay->setSpacing(14);

	// Hero card with large Durian OBS logo
	auto *hero = new QFrame(page);
	hero->setObjectName("infoStrip");
	auto *heroLay = new QHBoxLayout(hero);
	heroLay->setContentsMargins(16, 16, 16, 16);
	heroLay->setSpacing(16);

	heroLay->addWidget(new DurianLogoBadge(74, hero));

	auto *heroTxt = new QVBoxLayout();
	heroTxt->setSpacing(5);
	auto *title = new QLabel("Bienvenido a Durian Streaming Studio", hero);
	title->setObjectName("heroTitle");
	heroTxt->addWidget(title);

	auto *desc = new QLabel(
		"En menos de 2 minutos conectarás Twitch, YouTube y Kick, añadirás tu overlay y conocerás cada panel nativo.",
		hero);
	desc->setObjectName("stepLead");
	desc->setWordWrap(true);
	heroTxt->addWidget(desc);

	auto *statusRow = new QHBoxLayout();
	statusRow->setSpacing(8);
	m_enginePill = new QLabel("Iniciando motor local...", hero);
	m_enginePill->setObjectName("pillWarn");
	statusRow->addWidget(m_enginePill);
	statusRow->addStretch(1);
	heroTxt->addLayout(statusRow);

	heroLay->addLayout(heroTxt, 1);
	lay->addWidget(hero);

	// 3 quick highlights of what's included
	auto *grid = new QGridLayout();
	grid->setSpacing(10);

	auto makeFeatureCard = [&](const char *svgPath, const QString &heading, const QString &body) {
		auto *card = new QFrame(page);
		card->setObjectName("infoStrip");
		auto *cLay = new QVBoxLayout(card);
		cLay->setContentsMargins(12, 10, 12, 10);
		cLay->setSpacing(5);
		auto *hRow = new QHBoxLayout();
		hRow->setSpacing(7);
		auto *ic = new QLabel(card);
		ic->setPixmap(ui::svgIcon(svgPath, QColor("#E5B33A"), 15).pixmap(15, 15));
		ic->setFixedSize(16, 16);
		hRow->addWidget(ic);
		auto *h = new QLabel(heading, card);
		h->setObjectName("dockTitle");
		hRow->addWidget(h, 1);
		cLay->addLayout(hRow);
		auto *b = new QLabel(body, card);
		b->setObjectName("mutedText");
		b->setWordWrap(true);
		cLay->addWidget(b);
		return card;
	};

	grid->addWidget(makeFeatureCard(ui::icons::kSpark, "Durian Spark AI (Local / BYOK)",
					"Genera overlays HTML/CSS/JS por prompt con Ollama local o tu API Key, conectados al chat y alertas."),
			0, 0);
	grid->addWidget(makeFeatureCard(ui::icons::kSmartphone, "Multistream + Vertical 9:16",
					"Emite a la vez en YouTube, Kick, TikTok Live y Shorts en 1080×1920 con Audio Ducking en 1 clic."),
			0, 1);
	grid->addWidget(makeFeatureCard(ui::icons::kPen, "Screen Draw GPU + Radio FM",
					"Dibuja sobre tu directo sin latencia o inyecta +130 overlays (WoW, Fortnite, Radio Spotify) en 1 clic."),
			1, 0);
	grid->addWidget(makeFeatureCard(ui::icons::kChat, "Chat Transparente + Voces TTS",
					"Chat unificado Twitch, YouTube y Kick con voces Piper Neural, modelos .onnx y tema Durian Obsidian."),
			1, 1);
	lay->addLayout(grid);

	// Optional migration strip for existing OBS users
	auto *migrateStrip = new QFrame(page);
	migrateStrip->setObjectName("infoStrip");
	auto *migLay = new QHBoxLayout(migrateStrip);
	migLay->setContentsMargins(12, 10, 12, 10);
	migLay->setSpacing(10);

	auto *migLbl = new QLabel("¿Ya usabas OBS Studio? Importa tus escenas y perfiles sin perder nada.", migrateStrip);
	migLbl->setWordWrap(true);
	migLay->addWidget(migLbl, 1);

	auto *importBtn = new QPushButton("Importar de OBS", migrateStrip);
	importBtn->setIcon(ui::svgIcon(ui::icons::kDownload, QColor("#E5B33A"), 14));
	connect(importBtn, &QPushButton::clicked, this, [this]() {
		if (m_callbacks.onImportObs) {
			m_callbacks.onImportObs();
			flashFeedback("Asistente de importación de OBS abierto");
		}
	});
	migLay->addWidget(importBtn);
	lay->addWidget(migrateStrip);

	// Support & Donations strip (Buy Me a Coffee + QR, PayPal, GitHub)
	auto *donateStrip = new QFrame(page);
	donateStrip->setObjectName("donateStrip");
	auto *donLay = new QHBoxLayout(donateStrip);
	donLay->setContentsMargins(12, 10, 12, 10);
	donLay->setSpacing(12);

	const QPixmap qrPix = loadDonationQrPixmap(m_engine);
	if (!qrPix.isNull()) {
		auto *qrLbl = new QLabel(donateStrip);
		qrLbl->setFixedSize(64, 64);
		qrLbl->setAlignment(Qt::AlignCenter);
		qrLbl->setStyleSheet("background: #FFFFFF; border-radius: 6px; padding: 3px;");
		qrLbl->setPixmap(qrPix.scaled(58, 58, Qt::KeepAspectRatio, Qt::SmoothTransformation));
		qrLbl->setToolTip("Escanea para invitar un café en buymeacoffee.com/jentrena");
		donLay->addWidget(qrLbl);
	}

	auto *donBody = new QVBoxLayout();
	donBody->setSpacing(6);
	auto *donTitle = new QLabel("Apoya el desarrollo de Durian OBS", donateStrip);
	donTitle->setObjectName("dockTitle");
	donBody->addWidget(donTitle);

	auto *donDesc = new QLabel(
		"Proyecto gratuito y de código abierto. Si te ayuda en tus directos, puedes apoyar su desarrollo:",
		donateStrip);
	donDesc->setObjectName("mutedText");
	donDesc->setWordWrap(true);
	donBody->addWidget(donDesc);

	auto *donBtns = new QHBoxLayout();
	donBtns->setSpacing(7);

	auto *bmcBtn = new QPushButton("Invítame un café", donateStrip);
	bmcBtn->setObjectName("btnBmc");
	bmcBtn->setIcon(ui::svgIcon(kCoffeeSvg, QColor("#FDE68A"), 15));
	bmcBtn->setToolTip(QString::fromUtf8(kBuyMeACoffeeUrl));
	connect(bmcBtn, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(kBuyMeACoffeeUrl)));
		flashFeedback("Abriendo buymeacoffee.com/jentrena — ¡gracias por apoyar Durian OBS!");
	});
	donBtns->addWidget(bmcBtn);

	auto *ppBtn = new QPushButton("Donar con PayPal", donateStrip);
	ppBtn->setObjectName("btnPayPal");
	ppBtn->setIcon(ui::svgIcon(kPayPalSvg, QColor("#60A5FA"), 14));
	ppBtn->setToolTip(QString::fromUtf8(kPayPalUrl));
	connect(ppBtn, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(kPayPalUrl)));
		flashFeedback("Abriendo paypal.me/jentrena — ¡gracias por apoyar Durian OBS!");
	});
	donBtns->addWidget(ppBtn);

	auto *ghBtn = new QPushButton("Estrella en GitHub", donateStrip);
	ghBtn->setObjectName("btnQuiet");
	ghBtn->setIcon(ui::svgIcon(ui::icons::kStar, QColor("#D4A72C"), 14));
	ghBtn->setToolTip(QString::fromUtf8(kGitHubUrl));
	connect(ghBtn, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(kGitHubUrl)));
		flashFeedback("Abriendo repositorio en GitHub");
	});
	donBtns->addWidget(ghBtn);
	donBtns->addStretch(1);

	donBody->addLayout(donBtns);
	donLay->addLayout(donBody, 1);
	lay->addWidget(donateStrip);

	lay->addStretch(1);
	return page;
}

QWidget *OnboardingDialog::buildStepAccounts()
{
	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	auto *page = new QWidget(scroll);
	auto *lay = new QVBoxLayout(page);
	lay->setContentsMargins(0, 0, 6, 0);
	lay->setSpacing(10);

	auto *title = new QLabel("Conecta Twitch, YouTube y Kick", page);
	title->setObjectName("stepTitle");
	lay->addWidget(title);

	auto *lead = new QLabel(
		"Sin claves de desarrollador: conecta tus canales en 1 clic para unificar el chat, las alertas y los overlays.",
		page);
	lead->setObjectName("stepLead");
	lead->setWordWrap(true);
	lay->addWidget(lead);

	// Twitch Card
	auto *twCard = new QFrame(page);
	twCard->setObjectName("twitchStrip");
	auto *twLay = new QVBoxLayout(twCard);
	twLay->setContentsMargins(14, 12, 14, 12);
	twLay->setSpacing(8);

	auto *twTop = new QHBoxLayout();
	twTop->setSpacing(6);
	auto *twIconLbl = new QLabel(twCard);
	twIconLbl->setPixmap(ui::svgIcon(ui::icons::kTwitch, QColor("#A970FF"), 16).pixmap(16, 16));
	twTop->addWidget(twIconLbl);
	auto *twName = new QLabel("Twitch", twCard);
	twName->setObjectName("dockTitle");
	twTop->addWidget(twName);
	twTop->addStretch(1);
	m_twitchBadge = new QLabel("Desconectado", twCard);
	m_twitchBadge->setObjectName("pillIdle");
	twTop->addWidget(m_twitchBadge);
	twLay->addLayout(twTop);

	m_twitchDetail = new QLabel("Activa chat en vivo, comandos (!), sorteos, predicciones y cambio de título/juego.", twCard);
	m_twitchDetail->setObjectName("mutedText");
	m_twitchDetail->setWordWrap(true);
	twLay->addWidget(m_twitchDetail);

	auto *twBtnRow = new QHBoxLayout();
	auto *twBtn = new QPushButton("Conectar Twitch", twCard);
	twBtn->setObjectName("btnTwitch");
	twBtn->setIcon(ui::svgIcon(ui::icons::kTwitch, QColor("#FFFFFF"), 15));
	connect(twBtn, &QPushButton::clicked, this, &OnboardingDialog::startTwitchDeviceLogin);
	twBtnRow->addWidget(twBtn);
	twBtnRow->addStretch(1);
	twLay->addLayout(twBtnRow);

	// Device code box (shown during Twitch Device Code Grant)
	m_twitchCodeBox = new QWidget(twCard);
	m_twitchCodeBox->setStyleSheet(
		"background: #111216; border: 1px solid #D4A72C; border-radius: 5px;");
	auto *codeLay = new QHBoxLayout(m_twitchCodeBox);
	codeLay->setContentsMargins(10, 7, 10, 7);
	codeLay->setSpacing(8);

	m_twitchCodeLabel = new QLabel(m_twitchCodeBox);
	m_twitchCodeLabel->setFont(ui::monoFont(11, QFont::Bold));
	m_twitchCodeLabel->setStyleSheet("color: #FDE68A; border: none;");
	m_twitchCodeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	codeLay->addWidget(m_twitchCodeLabel, 1);

	auto *copyCodeBtn = new QPushButton("Copiar código", m_twitchCodeBox);
	copyCodeBtn->setObjectName("btnQuiet");
	connect(copyCodeBtn, &QPushButton::clicked, this, [this]() {
		if (QClipboard *cb = QApplication::clipboard()) {
			cb->setText(m_twitchCodeLabel->property("rawCode").toString());
			flashFeedback("Código de Twitch copiado al portapapeles");
		}
	});
	codeLay->addWidget(copyCodeBtn);

	auto *openActivateBtn = new QPushButton("Abrir twitch.tv/activate", m_twitchCodeBox);
	openActivateBtn->setObjectName("btnAccent");
	connect(openActivateBtn, &QPushButton::clicked, this, [this]() {
		const QString url = m_twitchVerifyUrl.isEmpty() ? QStringLiteral("https://www.twitch.tv/activate")
								: m_twitchVerifyUrl;
		QDesktopServices::openUrl(QUrl(url));
	});
	codeLay->addWidget(openActivateBtn);
	m_twitchCodeBox->hide();
	twLay->addWidget(m_twitchCodeBox);
	lay->addWidget(twCard);

	// YouTube Card
	auto *ytCard = new QFrame(page);
	ytCard->setObjectName("youtubeStrip");
	auto *ytLay = new QVBoxLayout(ytCard);
	ytLay->setContentsMargins(14, 12, 14, 12);
	ytLay->setSpacing(8);

	auto *ytTop = new QHBoxLayout();
	ytTop->setSpacing(6);
	auto *ytIconLbl = new QLabel(ytCard);
	ytIconLbl->setPixmap(ui::svgIcon(ui::icons::kYouTube, QColor("#FF3B3F"), 18).pixmap(18, 18));
	ytTop->addWidget(ytIconLbl);
	auto *ytName = new QLabel("YouTube Live", ytCard);
	ytName->setObjectName("dockTitle");
	ytTop->addWidget(ytName);
	ytTop->addStretch(1);
	m_ytBadge = new QLabel("Desconectado", ytCard);
	m_ytBadge->setObjectName("pillIdle");
	ytTop->addWidget(m_ytBadge);
	ytLay->addLayout(ytTop);

	m_ytDetail = new QLabel("Solo escribe tu @canal o pega el enlace de tu canal de YouTube para recibir el chat en directo (sin API Key).", ytCard);
	m_ytDetail->setObjectName("mutedText");
	m_ytDetail->setWordWrap(true);
	ytLay->addWidget(m_ytDetail);

	auto *ytActRow = new QHBoxLayout();
	ytActRow->setSpacing(8);

	m_ytUrlEdit = new QLineEdit(ytCard);
	m_ytUrlEdit->setPlaceholderText("@tu_canal o enlace de YouTube");
	connect(m_ytUrlEdit, &QLineEdit::returnPressed, this, &OnboardingDialog::startYouTubeConnect);
	ytActRow->addWidget(m_ytUrlEdit, 1);

	auto *ytBtn = new QPushButton("Conectar YouTube", ytCard);
	ytBtn->setObjectName("btnYouTube");
	ytBtn->setIcon(ui::svgIcon(ui::icons::kYouTube, QColor("#FFFFFF"), 16));
	connect(ytBtn, &QPushButton::clicked, this, &OnboardingDialog::startYouTubeConnect);
	ytActRow->addWidget(ytBtn);
	ytLay->addLayout(ytActRow);
	lay->addWidget(ytCard);

	// Kick.com Card
	auto *kickCard = new QFrame(page);
	kickCard->setObjectName("kickStrip");
	auto *kickLay = new QVBoxLayout(kickCard);
	kickLay->setContentsMargins(14, 10, 14, 10);
	kickLay->setSpacing(7);

	auto *kickTop = new QHBoxLayout();
	kickTop->setSpacing(6);
	auto *kickIconLbl = new QLabel(kickCard);
	kickIconLbl->setPixmap(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 15).pixmap(15, 15));
	kickTop->addWidget(kickIconLbl);
	auto *kickName = new QLabel("Kick.com", kickCard);
	kickName->setObjectName("dockTitle");
	kickTop->addWidget(kickName);
	kickTop->addStretch(1);
	m_kickBadge = new QLabel("Desconectado", kickCard);
	m_kickBadge->setObjectName("pillIdle");
	kickTop->addWidget(m_kickBadge);
	kickLay->addLayout(kickTop);

	m_kickDetail = new QLabel("Escribe tu canal de Kick para recibir el chat en vivo, alertas y estadísticas en tus overlays (sin API Key).", kickCard);
	m_kickDetail->setObjectName("mutedText");
	m_kickDetail->setWordWrap(true);
	kickLay->addWidget(m_kickDetail);

	auto *kickActRow = new QHBoxLayout();
	kickActRow->setSpacing(8);
	m_kickSlugEdit = new QLineEdit(kickCard);
	m_kickSlugEdit->setPlaceholderText("Tu canal de Kick (ej: jentrena o kick.com/jentrena)");
	connect(m_kickSlugEdit, &QLineEdit::returnPressed, this, &OnboardingDialog::startKickConnect);
	kickActRow->addWidget(m_kickSlugEdit, 1);

	auto *kickBtn = new QPushButton("Conectar Kick", kickCard);
	kickBtn->setObjectName("btnKick");
	kickBtn->setIcon(ui::svgIcon(ui::icons::kKick, QColor("#53FC18"), 14));
	connect(kickBtn, &QPushButton::clicked, this, &OnboardingDialog::startKickConnect);
	kickActRow->addWidget(kickBtn);
	kickLay->addLayout(kickActRow);

	// 2-click Cloudflare helper (auto-shown if Kick returns 403)
	m_kickCfBox = new QWidget(kickCard);
	auto *kCfLay = new QHBoxLayout(m_kickCfBox);
	kCfLay->setContentsMargins(0, 4, 0, 0);
	kCfLay->setSpacing(6);

	auto *kOpenBtn = new QPushButton("1. Abrir datos Kick (Ctrl+A, Ctrl+C)", m_kickCfBox);
	kOpenBtn->setObjectName("btnQuiet");
	connect(kOpenBtn, &QPushButton::clicked, this, [this]() {
		QString slug = m_kickSlugEdit ? m_kickSlugEdit->text().trimmed() : QString();
		slug.remove(QStringLiteral("https://kick.com/"), Qt::CaseInsensitive);
		slug.remove(QStringLiteral("@"));
		const QString url = !m_kickApiUrl.isEmpty()
					    ? m_kickApiUrl
					    : QStringLiteral("https://kick.com/api/v2/channels/%1").arg(slug.toLower());
		QDesktopServices::openUrl(QUrl(url));
		flashFeedback("En el navegador pulsa Ctrl+A y Ctrl+C, luego vuelve aquí y pulsa '2. Pegar y conectar'");
	});
	kCfLay->addWidget(kOpenBtn);

	auto *kPasteBtn = new QPushButton("2. Pegar y conectar", m_kickCfBox);
	kPasteBtn->setObjectName("btnKick");
	connect(kPasteBtn, &QPushButton::clicked, this, [this]() {
		if (!m_api || !m_api->isEngineReady()) return;
		const QString clip = QApplication::clipboard() ? QApplication::clipboard()->text().trimmed() : QString();
		if (clip.isEmpty()) {
			flashFeedback("Copia primero el texto de la página de Kick (Ctrl+A, Ctrl+C)", true);
			return;
		}
		QJsonObject body{{"rawChannelJson", clip}};
		if (m_kickSlugEdit && !m_kickSlugEdit->text().trimmed().isEmpty()) {
			body["channelSlug"] = m_kickSlugEdit->text().trimmed();
		}
		QNetworkReply *r = m_api->postJson(QStringLiteral("/auth/kick/connect"), body);
		connect(r, &QNetworkReply::finished, this, [this, r]() {
			const QByteArray raw = r->readAll();
			const bool ok = (r->error() == QNetworkReply::NoError);
			r->deleteLater();
			if (ok) {
				if (m_kickCfBox) m_kickCfBox->hide();
				pollAccountStatus();
				flashFeedback("¡Kick.com conectado y guardado para siempre!");
			} else {
				const QJsonObject obj = QJsonDocument::fromJson(raw).object();
				flashFeedback(obj.value("error").toString("No se pudo leer el JSON de Kick"), true);
			}
		});
	});
	kCfLay->addWidget(kPasteBtn);
	m_kickCfBox->hide();
	kickLay->addWidget(m_kickCfBox);
	lay->addWidget(kickCard);

	auto *refreshRow = new QHBoxLayout();
	auto *checkNowBtn = new QPushButton("Comprobar estado ahora", page);
	checkNowBtn->setObjectName("btnQuiet");
	connect(checkNowBtn, &QPushButton::clicked, this, [this]() {
		pollAccountStatus();
		flashFeedback("Comprobando cuentas conectadas...");
	});
	refreshRow->addWidget(checkNowBtn);
	refreshRow->addStretch(1);
	lay->addLayout(refreshRow);

	lay->addStretch(1);
	scroll->setWidget(page);
	return scroll;
}

QWidget *OnboardingDialog::buildStepOverlay()
{
	auto *page = new QWidget(this);
	auto *lay = new QVBoxLayout(page);
	lay->setContentsMargins(0, 0, 0, 0);
	lay->setSpacing(12);

	auto *topRow = new QHBoxLayout();
	auto *title = new QLabel("Añade el Overlay de Durian a tu escena", page);
	title->setObjectName("stepTitle");
	topRow->addWidget(title);
	topRow->addStretch(1);
	m_overlayStatusPill = new QLabel("Pendiente", page);
	m_overlayStatusPill->setObjectName("pillIdle");
	topRow->addWidget(m_overlayStatusPill);
	lay->addLayout(topRow);

	auto *lead = new QLabel(
		"El Overlay de Durian muestra alertas, widgets y eventos en directo sobre tu juego o cámara. "
		"Puedes insertarlo con un solo clic en tu escena actual de OBS.",
		page);
	lead->setObjectName("stepLead");
	lead->setWordWrap(true);
	lay->addWidget(lead);

	lay->addWidget(new OverlayPreviewWidget(page));

	// 1-Click injection actions
	auto *btnRow = new QHBoxLayout();
	btnRow->setSpacing(8);

	auto *injectMainBtn = new QPushButton("Añadir Durian Overlay (1920×1080)", page);
	injectMainBtn->setObjectName("btnAccent");
	injectMainBtn->setIcon(ui::svgIcon(ui::icons::kLayers, QColor("#111216"), 14));
	connect(injectMainBtn, &QPushButton::clicked, this,
		[this]() { injectMainOverlay("Durian Overlay", "/overlay.html"); });
	btnRow->addWidget(injectMainBtn);

	auto *injectAlertsBtn = new QPushButton("Solo Alertas", page);
	injectAlertsBtn->setIcon(ui::svgIcon(ui::icons::kBolt, QColor("#E5B33A"), 14));
	connect(injectAlertsBtn, &QPushButton::clicked, this,
		[this]() { injectMainOverlay("Durian · Alertas", "/overlays/alerts.html"); });
	btnRow->addWidget(injectAlertsBtn);

	auto *openGalleryBtn = new QPushButton("+130 Overlays", page);
	openGalleryBtn->setIcon(ui::svgIcon(ui::icons::kGrid, QColor("#E5B33A"), 14));
	connect(openGalleryBtn, &QPushButton::clicked, this, [this]() {
		if (m_callbacks.onRevealDock) {
			m_callbacks.onRevealDock(QStringLiteral("durian_dock_overlays"));
			flashFeedback("Panel Durian: Game Overlays abierto en OBS");
		}
	});
	btnRow->addWidget(openGalleryBtn);

	auto *openSparkBtn = new QPushButton("Spark AI", page);
	openSparkBtn->setIcon(ui::svgIcon(ui::icons::kSpark, QColor("#E5B33A"), 14));
	connect(openSparkBtn, &QPushButton::clicked, this, [this]() {
		if (m_callbacks.onRevealDock) {
			m_callbacks.onRevealDock(QStringLiteral("durian_dock_spark"));
			flashFeedback("Panel Durian: Spark AI abierto en OBS");
		}
	});
	btnRow->addWidget(openSparkBtn);
	lay->addLayout(btnRow);

	// Copyable local URL strip
	auto *urlStrip = new QFrame(page);
	urlStrip->setObjectName("infoStrip");
	auto *uLay = new QHBoxLayout(urlStrip);
	uLay->setContentsMargins(10, 8, 10, 8);
	uLay->setSpacing(8);

	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	const QString mainUrl = base + QStringLiteral("/overlay.html");

	auto *uHint = new QLabel("URL del overlay:", urlStrip);
	uHint->setObjectName("mutedText");
	uLay->addWidget(uHint);

	m_overlayUrlLabel = new QLabel(mainUrl, urlStrip);
	m_overlayUrlLabel->setObjectName("codeUrl");
	m_overlayUrlLabel->setFont(ui::monoFont(9, QFont::Normal));
	m_overlayUrlLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	uLay->addWidget(m_overlayUrlLabel, 1);

	auto *copyBtn = new QPushButton("Copiar URL", urlStrip);
	copyBtn->setObjectName("btnQuiet");
	connect(copyBtn, &QPushButton::clicked, this, [this]() {
		if (QClipboard *cb = QApplication::clipboard()) {
			cb->setText(m_overlayUrlLabel->text());
			flashFeedback("URL del Overlay de Durian copiada al portapapeles");
		}
	});
	uLay->addWidget(copyBtn);
	lay->addWidget(urlStrip);

	lay->addStretch(1);
	return page;
}

QWidget *OnboardingDialog::buildStepDocksMap()
{
	auto *page = new QWidget(this);
	auto *lay = new QVBoxLayout(page);
	lay->setContentsMargins(0, 0, 0, 0);
	lay->setSpacing(8);

	auto *title = new QLabel("Dónde está cada herramienta en Durian OBS", page);
	title->setObjectName("stepTitle");
	lay->addWidget(title);

	auto *lead = new QLabel(
		"Todos los paneles viven en el menú Paneles de OBS. Haz clic en cualquier tarjeta para abrirlo ahora mismo en tu consola.",
		page);
	lead->setObjectName("stepLead");
	lead->setWordWrap(true);
	lay->addWidget(lead);

	// Category filter bar
	auto *filterRow = new QHBoxLayout();
	filterRow->setSpacing(6);
	auto *gridHost = new ResponsiveDocksGrid();

	struct FilterDef {
		const char *label;
		const char *cat;
	};
	static constexpr FilterDef kFilters[] = {
		{"Todos (15)", ""},
		{"Emisión", "Emisión"},
		{"Interacción", "Interacción"},
		{"Creativo", "Creativo"},
		{"Sistema", "Sistema"},
	};

	auto filterBtns = std::make_shared<QVector<QPushButton *>>();
	for (int i = 0; i < 5; ++i) {
		auto *fb = new QPushButton(QString::fromUtf8(kFilters[i].label), page);
		fb->setCheckable(true);
		fb->setChecked(i == 0);
		fb->setObjectName(i == 0 ? "btnAccent" : "btnQuiet");
		fb->setCursor(Qt::PointingHandCursor);
		const QString cat = QString::fromUtf8(kFilters[i].cat);
		connect(fb, &QPushButton::clicked, this, [gridHost, filterBtns, fb, cat]() {
			for (QPushButton *b : *filterBtns) {
				b->setChecked(b == fb);
				ui::setWidgetRole(b, b == fb ? QStringLiteral("btnAccent") : QStringLiteral("btnQuiet"));
			}
			gridHost->setFilterCategory(cat);
		});
		filterBtns->push_back(fb);
		filterRow->addWidget(fb);
	}
	filterRow->addStretch(1);
	lay->addLayout(filterRow);

	auto *scroll = new QScrollArea(page);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	struct DockEntry {
		const char *id;
		const char *title;
		const char *desc;
		const char *category;
		const char *icon;
	};
	static constexpr DockEntry kDocks[] = {
		{"durian_dock_dashboard", "Gestor del Stream + Ducking",
		 "Título, categoría Twitch/YouTube, escenas y Audio Ducking en 1 clic.", "Emisión", ui::icons::kSliders},
		{"durian_dock_multistream", "Multistream + Vertical 9:16",
		 "Emite a YouTube, Kick, TikTok Live y Shorts en 1080×1920 nativo.", "Emisión", ui::icons::kBroadcast},
		{"durian_dock_quickactions", "Acciones Rápidas",
		 "Consola tipo Stream Deck con bancos de directo, chat y escenas.", "Emisión", ui::icons::kBolt},
		{"durian_dock_streamdeck", "Elgato Stream Deck",
		 "Plugin, perfil automático, pack de 16 iconos y medidores VU en vivo.", "Emisión", ui::icons::kGrid},
		{"durian_dock_chat", "Chat Multistream",
		 "Lee y responde a Twitch, YouTube y Kick desde un mismo chat.", "Interacción", ui::icons::kChat},
		{"durian_dock_activity", "Feed de Actividad",
		 "Historial en vivo de follows, subs, bits, raids y Super Chats.", "Interacción", ui::icons::kBolt},
		{"durian_dock_commands", "Comandos (!)",
		 "Comandos personalizados con variables dinámicas y cooldowns.", "Interacción", ui::icons::kTerminal},
		{"durian_dock_giveaway", "Sorteos",
		 "Organiza sorteos con palabra clave directo desde el chat.", "Interacción", ui::icons::kGift},
		{"durian_dock_prediction", "Predicciones",
		 "Crea encuestas con puntos de canal para tu audiencia.", "Interacción", ui::icons::kStar},
		{"durian_dock_spark", "Durian Spark AI",
		 "Genera overlays HTML/CSS/JS por prompt con Ollama local o BYOK.", "Creativo", ui::icons::kSpark},
		{"durian_dock_overlays", "Game Overlays (+135)",
		 "WoW Forever/Alianza, Radio FM con Spotify, Fortnite y +130 packs.", "Creativo", ui::icons::kLayers},
		{"durian_dock_screendraw", "Screen Draw (GPU)",
		 "Dibuja y anota en vivo sobre tu directo (modo láser y ESC).", "Creativo", ui::icons::kPen},
		{"durian_dock_socialmedia", "Social Media (Bucle)",
		 "Alertas 3D automáticas de redes cada X seg/min en GPU.", "Creativo", ui::icons::kMegaphone},
		{"durian_dock_kpi", "Estadísticas",
		 "Gráficos nativos de audiencia, retención e ingresos estimados.", "Sistema", ui::icons::kChart},
		{"durian_dock_config", "Configuración",
		 "Cuentas Twitch/YouTube/Kick, motor local, tema y actualizaciones.", "Sistema", ui::icons::kSettings},
	};

	for (const auto &d : kDocks) {
		auto *card = new DockMapCard(
			QString::fromUtf8(d.title), QString::fromUtf8(d.desc), QString::fromUtf8(d.category), d.icon,
			[this, id = QString::fromUtf8(d.id), name = QString::fromUtf8(d.title)]() {
				if (m_callbacks.onRevealDock) {
					m_callbacks.onRevealDock(id);
					flashFeedback(QString("Panel '%1' mostrado en OBS").arg(name));
				}
			},
			gridHost);
		gridHost->addCard(card, QString::fromUtf8(d.category));
	}

	scroll->setWidget(gridHost);
	lay->addWidget(scroll, 1);
	return page;
}

QWidget *OnboardingDialog::buildStepReady()
{
	auto *page = new QWidget(this);
	auto *lay = new QVBoxLayout(page);
	lay->setContentsMargins(0, 0, 0, 0);
	lay->setSpacing(12);

	auto *title = new QLabel("Chat transparente, TTS y resumen final", page);
	title->setObjectName("stepTitle");
	lay->addWidget(title);

	auto *lead = new QLabel(
		"Prueba el chat transparente sobre juegos con lectura por voz (TTS) integrada y revisa que todo esté listo.",
		page);
	lead->setObjectName("stepLead");
	lead->setWordWrap(true);
	lay->addWidget(lead);

	// Transparent Chat + TTS interactive strip
	auto *chatStrip = new QFrame(page);
	chatStrip->setObjectName("infoStrip");
	auto *chatLay = new QHBoxLayout(chatStrip);
	chatLay->setContentsMargins(14, 12, 14, 12);
	chatLay->setSpacing(12);

	auto *chatTxt = new QVBoxLayout();
	chatTxt->setSpacing(3);
	auto *cTitle = new QLabel("Chat Transparente + Gestor de Voces TTS", chatStrip);
	cTitle->setObjectName("dockTitle");
	auto *cDesc = new QLabel(
		"Atajo Ctrl+Shift+T · Modo Juego click-through, catálogo de voces Piper Neural en 1 clic, modelos .onnx propios y voces de Windows.",
		chatStrip);
	cDesc->setObjectName("mutedText");
	cDesc->setWordWrap(true);
	chatTxt->addWidget(cTitle);
	chatTxt->addWidget(cDesc);
	chatLay->addLayout(chatTxt, 1);

	auto *tryChatBtn = new QPushButton("Probar Chat Transparente", chatStrip);
	tryChatBtn->setObjectName("btnAccent");
	tryChatBtn->setIcon(ui::svgIcon(ui::icons::kChat, QColor("#111216"), 14));
	connect(tryChatBtn, &QPushButton::clicked, this, [this]() {
		if (m_callbacks.onToggleTransparentChat) {
			m_callbacks.onToggleTransparentChat();
			flashFeedback("Chat transparente alternado (Ctrl+Shift+T)");
		}
	});
	chatLay->addWidget(tryChatBtn);
	lay->addWidget(chatStrip);

	// Live Setup Summary Checklist
	auto *sumCard = new QFrame(page);
	sumCard->setObjectName("infoStrip");
	auto *sumLay = new QVBoxLayout(sumCard);
	sumLay->setContentsMargins(14, 12, 14, 12);
	sumLay->setSpacing(8);

	auto *sumHeader = new QLabel("Resumen de tu configuración", sumCard);
	sumHeader->setObjectName("dockTitle");
	sumLay->addWidget(sumHeader);

	auto addSummaryRow = [&](const char *svgPath, const QColor &icCol, const QString &label, QLabel **outPill) {
		auto *row = new QHBoxLayout();
		row->setSpacing(8);
		auto *ic = new QLabel(sumCard);
		ic->setPixmap(ui::svgIcon(svgPath, icCol, 15).pixmap(15, 15));
		ic->setFixedSize(16, 16);
		row->addWidget(ic);
		auto *lbl = new QLabel(label, sumCard);
		auto *pill = new QLabel("Pendiente", sumCard);
		pill->setObjectName("pillIdle");
		row->addWidget(lbl);
		row->addStretch(1);
		row->addWidget(pill);
		sumLay->addLayout(row);
		*outPill = pill;
	};

	addSummaryRow(ui::icons::kBolt, QColor("#E5B33A"), "Motor local Durian Engine", &m_sumEngine);
	addSummaryRow(ui::icons::kTwitch, QColor("#A970FF"), "Cuenta de Twitch", &m_sumTwitch);
	addSummaryRow(ui::icons::kYouTube, QColor("#FF3B3F"), "Cuenta de YouTube Live", &m_sumYouTube);
	addSummaryRow(ui::icons::kKick, QColor("#53FC18"), "Cuenta de Kick.com", &m_sumKick);
	addSummaryRow(ui::icons::kLayers, QColor("#E5B33A"), "Overlay de Durian en escena", &m_sumOverlay);
	lay->addWidget(sumCard);

	auto *hubRow = new QHBoxLayout();
	hubRow->setSpacing(8);
	auto *hubBtn = new QPushButton("Abrir Durian Studio Hub", page);
	hubBtn->setObjectName("btnQuiet");
	connect(hubBtn, &QPushButton::clicked, this, [this]() {
		if (m_callbacks.onOpenHub) m_callbacks.onOpenHub();
	});
	hubRow->addWidget(hubBtn);

	auto *bmcBtn2 = new QPushButton("Invítame un café", page);
	bmcBtn2->setObjectName("btnBmc");
	bmcBtn2->setIcon(ui::svgIcon(kCoffeeSvg, QColor("#FDE68A"), 14));
	connect(bmcBtn2, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(kBuyMeACoffeeUrl)));
		flashFeedback("Abriendo buymeacoffee.com/jentrena — ¡gracias!");
	});
	hubRow->addWidget(bmcBtn2);

	auto *ppBtn2 = new QPushButton("Donar con PayPal", page);
	ppBtn2->setObjectName("btnPayPal");
	ppBtn2->setIcon(ui::svgIcon(kPayPalSvg, QColor("#60A5FA"), 14));
	connect(ppBtn2, &QPushButton::clicked, this, [this]() {
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(kPayPalUrl)));
		flashFeedback("Abriendo paypal.me/jentrena — ¡gracias!");
	});
	hubRow->addWidget(ppBtn2);
	hubRow->addStretch(1);
	lay->addLayout(hubRow);

	lay->addStretch(1);
	return page;
}

void OnboardingDialog::goToStep(int index)
{
	if (index < 0 || index > 4) return;
	m_currentStep = index;
	m_stack->setCurrentIndex(index);
	m_prevBtn->setEnabled(index > 0);
	m_nextBtn->setText(index == 4 ? "Empezar a emitir" : "Siguiente");
	updateStepNavStyles();
	if (index == 1 || index == 4) {
		pollAccountStatus();
	}
}

void OnboardingDialog::updateStepNavStyles()
{
	const bool stepDone[5] = {
		m_engine && m_engine->isReady(),
		m_twitchConnected || m_ytConnected || m_kickConnected,
		m_overlayInjected,
		m_currentStep > 3,
		(m_twitchConnected || m_ytConnected || m_kickConnected) && m_overlayInjected,
	};

	static constexpr const char *kStepIcons[5] = {
		ui::icons::kSpark, ui::icons::kBroadcast, ui::icons::kLayers, ui::icons::kGrid, ui::icons::kShield,
	};

	for (int i = 0; i < 5; ++i) {
		if (!m_stepButtons[i]) continue;
		const bool active = (i == m_currentStep);
		const QString role = active ? QStringLiteral("stepNavActive")
					    : (stepDone[i] ? QStringLiteral("stepNavDone") : QStringLiteral("stepNav"));
		ui::setWidgetRole(m_stepButtons[i], role);
		const QColor icCol = active ? QColor("#E5B33A") : (stepDone[i] ? QColor("#2EB67D") : QColor("#949CAE"));
		m_stepButtons[i]->setIcon(ui::svgIcon(kStepIcons[i], icCol, 15));
	}
}

void OnboardingDialog::pollAccountStatus()
{
	const bool ready = m_engine && m_engine->isReady();
	if (m_enginePill) {
		m_enginePill->setText(ready ? QString("Motor local listo (%1)").arg(m_engine->baseUrl())
					    : QString("Iniciando motor local..."));
		ui::setWidgetRole(m_enginePill, ready ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));
	}

	if (m_overlayUrlLabel && m_engine) {
		m_overlayUrlLabel->setText(m_engine->baseUrl() + QStringLiteral("/overlay.html"));
	}

	updateSummaryChecklist();
	updateStepNavStyles();

	if (!m_api || !m_api->isEngineReady()) return;

	QNetworkReply *twReply = m_api->get(QStringLiteral("/auth/status"));
	connect(twReply, &QNetworkReply::finished, this, [this, twReply]() {
		if (twReply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(twReply->readAll()).object();
			const bool twAuth = obj.value("twitchAuthenticated").toBool(false);
			const QJsonObject user = obj.value("twitchUser").toObject();
			const QString login = user.value("login").toString();
			const QString display = user.value("displayName").toString(login);
			m_twitchConnected = twAuth && !login.isEmpty();

			if (m_twitchConnected) {
				m_twitchBadge->setText("Conectado");
				ui::setWidgetRole(m_twitchBadge, QStringLiteral("pillOk"));
				m_twitchDetail->setText(QString("Canal activo: %1 (@%2)").arg(display, login));
			} else {
				m_twitchBadge->setText("Desconectado");
				ui::setWidgetRole(m_twitchBadge, QStringLiteral("pillIdle"));
			}
			updateSummaryChecklist();
			updateStepNavStyles();
		}
		twReply->deleteLater();
	});

	QNetworkReply *ytReply = m_api->get(QStringLiteral("/youtube/status"));
	connect(ytReply, &QNetworkReply::finished, this, [this, ytReply]() {
		if (ytReply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(ytReply->readAll()).object();
			m_ytConnected = obj.value("authenticated").toBool(false);
			if (m_ytConnected) {
				const QJsonObject u = obj.value("user").toObject();
				const QString chTitle = u.value("displayName").toString(
					u.value("login").toString("Canal conectado"));
				const QString rawMode = obj.value("authMode").toString();
				const QString mode = rawMode == "oauth" ? "OAuth 2.0" : (rawMode == "apikey" ? "API Key" : "Directo");
				m_ytBadge->setText("Conectado");
				ui::setWidgetRole(m_ytBadge, QStringLiteral("pillOk"));
				m_ytDetail->setText(QString("Canal de YouTube: %1 (%2)").arg(chTitle, mode));
			} else {
				m_ytBadge->setText("Desconectado");
				ui::setWidgetRole(m_ytBadge, QStringLiteral("pillIdle"));
			}
			updateSummaryChecklist();
			updateStepNavStyles();
		}
		ytReply->deleteLater();
	});

	QNetworkReply *kickReply = m_api->get(QStringLiteral("/kick/status"));
	connect(kickReply, &QNetworkReply::finished, this, [this, kickReply]() {
		if (kickReply->error() == QNetworkReply::NoError) {
			const QJsonObject obj = QJsonDocument::fromJson(kickReply->readAll()).object();
			m_kickConnected = obj.value("authenticated").toBool(false);
			if (m_kickConnected) {
				const QJsonObject u = obj.value("user").toObject();
				const QString chTitle = u.value("displayName").toString(u.value("login").toString("Kick"));
				if (m_kickBadge) {
					m_kickBadge->setText("Conectado");
					ui::setWidgetRole(m_kickBadge, QStringLiteral("pillOk"));
				}
				if (m_kickDetail) {
					m_kickDetail->setText(QString("Canal de Kick: %1 (Directo)").arg(chTitle));
				}
			} else if (m_kickBadge) {
				m_kickBadge->setText("Desconectado");
				ui::setWidgetRole(m_kickBadge, QStringLiteral("pillIdle"));
			}
			updateSummaryChecklist();
			updateStepNavStyles();
		}
		kickReply->deleteLater();
	});
}

void OnboardingDialog::startTwitchDeviceLogin()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashFeedback("Espera unos segundos a que arranque el motor local", true);
		return;
	}

	flashFeedback("Solicitando código de activación a Twitch...");
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/device"), QJsonObject{});
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		const auto err = reply->error();
		reply->deleteLater();

		const QJsonObject obj = QJsonDocument::fromJson(raw).object();
		const QString deviceCode = obj.value("device_code").toString();
		const QString userCode = obj.value("user_code").toString();
		const QString verifyUri = obj.value("verification_uri").toString("https://www.twitch.tv/activate");
		const int intervalSec = qMax(5, obj.value("interval").toInt(5));

		if (err != QNetworkReply::NoError || deviceCode.isEmpty() || userCode.isEmpty()) {
			const QString msg = obj.value("error").toString(
				"No se pudo obtener el código de Twitch. Comprueba tu conexión a internet.");
			flashFeedback(msg, true);
			return;
		}

		m_twitchDeviceCode = deviceCode;
		m_twitchVerifyUrl = verifyUri;
		m_twitchCodeLabel->setProperty("rawCode", userCode);
		m_twitchCodeLabel->setText(QString("Código Twitch: %1").arg(userCode));
		m_twitchCodeBox->show();

		if (QClipboard *cb = QApplication::clipboard()) {
			cb->setText(userCode);
		}
		QDesktopServices::openUrl(QUrl(verifyUri));
		flashFeedback(QString("Código %1 copiado al portapapeles. Pégalo en Twitch para autorizar.").arg(userCode));

		m_twitchPollTimer->setInterval(intervalSec * 1000);
		m_twitchPollTimer->start();
	});
}

void OnboardingDialog::pollTwitchDeviceLogin()
{
	if (!m_api || !m_api->isEngineReady() || m_twitchDeviceCode.isEmpty()) {
		m_twitchPollTimer->stop();
		return;
	}

	QJsonObject body;
	body["device_code"] = m_twitchDeviceCode;
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/device/poll"), body);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		reply->deleteLater();

		const QJsonObject obj = QJsonDocument::fromJson(raw).object();
		const QString status = obj.value("status").toString();
		if (status == "authenticated") {
			m_twitchPollTimer->stop();
			m_twitchDeviceCode.clear();
			m_twitchCodeBox->hide();
			if (m_api) m_api->refreshChannelLogin();
			pollAccountStatus();
			flashFeedback("¡Cuenta de Twitch conectada correctamente!");
		} else if (status == "pending") {
			const QString errType = obj.value("error").toString();
			if (errType == "expired_token" || errType == "access_denied") {
				m_twitchPollTimer->stop();
				m_twitchDeviceCode.clear();
				m_twitchCodeBox->hide();
				flashFeedback("El código de Twitch caducó o fue cancelado. Pulsa 'Conectar Twitch' de nuevo.",
					      true);
			}
		}
	});
}

void OnboardingDialog::startYouTubeConnect()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashFeedback("Espera unos segundos a que arranque el motor local", true);
		return;
	}

	const QString handle = m_ytUrlEdit ? m_ytUrlEdit->text().trimmed() : QString();
	if (handle.isEmpty()) {
		flashFeedback("Escribe tu @canal o pega el enlace de tu canal de YouTube arriba", true);
		if (m_ytUrlEdit) m_ytUrlEdit->setFocus();
		return;
	}

	flashFeedback("Conectando tu canal de YouTube Live (sin API Key)...");
	QJsonObject body{{"channelHandleOrId", handle}};
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/youtube/quick-connect"), body);
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		const bool ok = (reply->error() == QNetworkReply::NoError);
		reply->deleteLater();

		if (ok) {
			pollAccountStatus();
			flashFeedback("¡Canal de YouTube conectado correctamente! Ya recibirás el chat en directo.");
		} else {
			const QJsonObject obj = QJsonDocument::fromJson(raw).object();
			const QString msg = obj.value("message").toString(
				obj.value("error").toString("No se encontró ese canal de YouTube. Prueba con @TuCanal."));
			flashFeedback(msg, true);
		}
	});
}

void OnboardingDialog::startKickConnect()
{
	if (!m_api || !m_api->isEngineReady()) {
		flashFeedback("Espera unos segundos a que arranque el motor local", true);
		return;
	}
	const QString slug = m_kickSlugEdit ? m_kickSlugEdit->text().trimmed() : QString();
	if (slug.isEmpty()) {
		flashFeedback("Escribe tu canal de Kick arriba (ej: jentrena)", true);
		if (m_kickSlugEdit) m_kickSlugEdit->setFocus();
		return;
	}
	flashFeedback("Conectando tu canal de Kick.com...");
	QNetworkReply *reply = m_api->postJson(QStringLiteral("/auth/kick/connect"), QJsonObject{{"channelSlug", slug}});
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		const QByteArray raw = reply->readAll();
		const bool ok = (reply->error() == QNetworkReply::NoError);
		reply->deleteLater();
		if (ok) {
			if (m_kickCfBox) m_kickCfBox->hide();
			pollAccountStatus();
			flashFeedback("¡Canal de Kick.com conectado correctamente! Chat y overlays activos.");
		} else {
			const QJsonObject obj = QJsonDocument::fromJson(raw).object();
			if (obj.value("cloudflareBlocked").toBool(false)) {
				m_kickApiUrl = obj.value("channelApiUrl").toString();
				if (m_kickCfBox) m_kickCfBox->show();
				flashFeedback("Cloudflare bloqueó la consulta directa: pulsa '1. Abrir datos Kick', copia (Ctrl+A, Ctrl+C) y pulsa '2. Pegar y conectar'.", true);
			} else {
				flashFeedback(obj.value("error").toString("No se pudo conectar ese canal en Kick.com."), true);
			}
		}
	});
}

void OnboardingDialog::updateSummaryChecklist()
{
	const bool ready = m_engine && m_engine->isReady();
	if (m_sumEngine) {
		m_sumEngine->setText(ready ? "Listo" : "Iniciando");
		ui::setWidgetRole(m_sumEngine, ready ? QStringLiteral("pillOk") : QStringLiteral("pillWarn"));
	}
	if (m_sumTwitch) {
		m_sumTwitch->setText(m_twitchConnected ? "Conectado" : "Opcional");
		ui::setWidgetRole(m_sumTwitch, m_twitchConnected ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));
	}
	if (m_sumYouTube) {
		m_sumYouTube->setText(m_ytConnected ? "Conectado" : "Opcional");
		ui::setWidgetRole(m_sumYouTube, m_ytConnected ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));
	}
	if (m_sumKick) {
		m_sumKick->setText(m_kickConnected ? "Conectado" : "Opcional");
		ui::setWidgetRole(m_sumKick, m_kickConnected ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));
	}
	if (m_sumOverlay) {
		m_sumOverlay->setText(m_overlayInjected ? "Añadido a la escena" : "Puedes añadirlo después");
		ui::setWidgetRole(m_sumOverlay, m_overlayInjected ? QStringLiteral("pillOk") : QStringLiteral("pillIdle"));
	}
}

void OnboardingDialog::injectMainOverlay(const QString &sourceName, const QString &pathSuffix)
{
	const QString base = m_engine ? m_engine->baseUrl() : QStringLiteral("http://127.0.0.1:3000");
	const QString url = base + pathSuffix;
	QString err;
	if (SceneInjector::injectBrowserSource(sourceName, url, 1920, 1080, 60, false, &err)) {
		m_overlayInjected = true;
		if (m_overlayStatusPill) {
			m_overlayStatusPill->setText("Añadido");
			ui::setWidgetRole(m_overlayStatusPill, QStringLiteral("pillOk"));
		}
		updateSummaryChecklist();
		updateStepNavStyles();
		flashFeedback(QString("'%1' añadido a tu escena activa de OBS (1920×1080)").arg(sourceName));
	} else {
		flashFeedback(err.isEmpty() ? QString("No hay una escena activa en OBS para insertar el overlay") : err, true);
	}
}

void OnboardingDialog::flashFeedback(const QString &msg, bool isAlert)
{
	m_feedbackLabel->setStyleSheet(
		isAlert ? "background: #2C1518; color: #FFD8D9; border: 1px solid #E5484D; border-radius: 5px; "
			  "padding: 6px 10px; font-size: 11px; font-weight: 600;"
			: "background: #1C1D24; color: #F7E19C; border: 1px solid #D4A72C; border-radius: 5px; "
			  "padding: 6px 10px; font-size: 11px; font-weight: 600;");
	m_feedbackLabel->setText(msg);
	m_feedbackLabel->show();
	m_feedbackTimer->start(3200);
}

// Clickable, word-wrapping card with semantic SVG icon for Step 4 docks map (never clips text!)
class DockMapCard : public QFrame {
public:
	DockMapCard(const QString &title, const QString &desc, const QString &categoryTag, const char *svgIconPath,
		    std::function<void()> onClick, QWidget *parent = nullptr)
		: QFrame(parent),
		  m_onClick(std::move(onClick))
	{
		setObjectName("dockMapCard");
		setCursor(Qt::PointingHandCursor);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
		setStyleSheet(
			"QFrame#dockMapCard { background: #181C26; border: 1px solid #282E3E; border-radius: 7px; }"
			"QFrame#dockMapCard:hover { background: #1F2432; border-color: #E5B33A; }");

		auto *lay = new QVBoxLayout(this);
		lay->setContentsMargins(12, 10, 12, 10);
		lay->setSpacing(5);

		auto *topRow = new QHBoxLayout();
		topRow->setSpacing(7);

		if (svgIconPath) {
			auto *ic = new QLabel(this);
			ic->setPixmap(ui::svgIcon(svgIconPath, QColor("#E5B33A"), 15).pixmap(15, 15));
			ic->setStyleSheet("background: transparent; border: none;");
			ic->setFixedSize(16, 16);
			topRow->addWidget(ic, 0, Qt::AlignVCenter);
		}

		auto *titleLbl = new QLabel(title, this);
		titleLbl->setStyleSheet("color: #F3EFE6; font-size: 12px; font-weight: 700; background: transparent; border: none;");
		titleLbl->setWordWrap(true);
		topRow->addWidget(titleLbl, 1);

		auto *catLbl = new QLabel(categoryTag, this);
		catLbl->setStyleSheet(
			"color: #E5B33A; background: rgba(229,179,58,22); border: 1px solid rgba(229,179,58,68); "
			"border-radius: 4px; padding: 1px 7px; font-size: 10px; font-weight: 600;");
		catLbl->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		topRow->addWidget(catLbl, 0, Qt::AlignTop);
		lay->addLayout(topRow);

		auto *descLbl = new QLabel(desc, this);
		descLbl->setStyleSheet("color: #949CAE; font-size: 11px; background: transparent; border: none;");
		descLbl->setWordWrap(true);
		lay->addWidget(descLbl);
	}

protected:
	void mouseReleaseEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton && rect().contains(event->pos()) && m_onClick) {
			m_onClick();
		}
		QFrame::mouseReleaseEvent(event);
	}

private:
	std::function<void()> m_onClick;
};

// Responsive container that switches automatically between 2 columns and 1 column with zero clipping
class ResponsiveDocksGrid : public QWidget {
public:
	explicit ResponsiveDocksGrid(QWidget *parent = nullptr) : QWidget(parent)
	{
		setProperty("durianRoot", true);
		m_grid = new QGridLayout(this);
		m_grid->setContentsMargins(0, 2, 6, 4);
		m_grid->setSpacing(8);
	}

	void addCard(QWidget *card, const QString &category)
	{
		m_cards.push_back({card, category});
		reflow();
	}

	void setFilterCategory(const QString &cat)
	{
		m_filter = cat;
		reflow();
	}

protected:
	void resizeEvent(QResizeEvent *event) override
	{
		QWidget::resizeEvent(event);
		const int cols = (width() >= 470) ? 2 : 1;
		if (cols != m_cols) {
			m_cols = cols;
			reflow();
		}
	}

private:
	struct CardEntry {
		QWidget *widget = nullptr;
		QString category;
	};

	void reflow()
	{
		while (m_grid->count() > 0) {
			m_grid->takeAt(0);
		}
		m_grid->setColumnStretch(0, 1);
		m_grid->setColumnStretch(1, m_cols > 1 ? 1 : 0);

		int visIdx = 0;
		for (const auto &c : m_cards) {
			const bool show = m_filter.isEmpty() || c.category == m_filter;
			c.widget->setVisible(show);
			if (show) {
				m_grid->addWidget(c.widget, visIdx / m_cols, visIdx % m_cols);
				++visIdx;
			}
		}
		m_grid->setRowStretch((visIdx + m_cols - 1) / m_cols + 1, 1);
	}

	QGridLayout *m_grid = nullptr;
	QVector<CardEntry> m_cards;
	QString m_filter;
	int m_cols = 2;
};

} // namespace durian
