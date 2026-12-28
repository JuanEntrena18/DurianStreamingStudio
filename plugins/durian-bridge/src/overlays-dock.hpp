/******************************************************************************
    Durian Streaming Studio — 100% Native Qt 6 Visual Game Overlays Gallery
    Responsive visual card grid (QPainter mini-previews), Pack/Type/Orientation
    filters & 1-Click direct libobs Browser Source injection (auto 16:9 / 9:16)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>

namespace durian {

class DurianApiClient;
class EngineManager;

enum class OverlayKind : int {
	Gameplay = 0,
	JustChatting,
	Alerts,
	SceneSlate, // Start / BRB / Ending / Transition
	Chat,
	Widget,
};

struct OverlayEntry {
	QString displayName;
	QString packKey;   // "cyberpunk", "fortnite", "wow_horde", ...
	QString packLabel; // "Cyberpunk", "Fortnite", "WoW Horda", ...
	QString kindLabel; // "Gameplay", "Alertas", ...
	OverlayKind kind = OverlayKind::Gameplay;
	bool isVertical = false;
	QColor primaryColor;
	QColor secondaryColor;
	QString relPath; // relative to overlays/
};

class OverlayCatalogModel : public QAbstractListModel {
	Q_OBJECT

public:
	enum Roles {
		NameRole = Qt::UserRole + 1,
		PackKeyRole,
		PackLabelRole,
		KindRole,
		KindLabelRole,
		VerticalRole,
		PrimaryColorRole,
		SecondaryColorRole,
		RelPathRole,
	};

	explicit OverlayCatalogModel(QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	void setEntries(QVector<OverlayEntry> entries);

private:
	QVector<OverlayEntry> m_entries;
};

class OverlayFilterProxyModel : public QSortFilterProxyModel {
	Q_OBJECT

public:
	explicit OverlayFilterProxyModel(QObject *parent = nullptr);

	void setSearchText(const QString &text);
	void setPackFilter(const QString &packKey);
	void setKindFilter(int kindInt);       // -1 = all
	void setOrientationFilter(int orient); // 0 = all, 1 = 16:9, 2 = 9:16

protected:
	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
	QString m_search;
	QString m_pack = QStringLiteral("all");
	int m_kind = -1;
	int m_orient = 0;
};

class OverlaysDockWidget : public QWidget {
	Q_OBJECT

public:
	explicit OverlaysDockWidget(EngineManager *engine, DurianApiClient *api, std::function<void()> onOpenWebGallery,
				    QWidget *parent = nullptr);
	~OverlaysDockWidget() override = default;

	void scanLocalOverlays();

private:
	static bool isModularOverlay(const QString &relPath);
	void updateCountAndSelection();
	void injectIndex(const QModelIndex &proxyIdx);
	void injectSelectedOverlay();
	void previewSelectedOverlay();
	void openModularStudio();
	void injectCustomUrl();
	QString buildOverlayUrl(const QString &relPath, const QString &widgetId = {},
				const QStringList &hiddenWidgets = {}) const;
	void flashStatus(const QString &msg, bool isAlert = false);

	EngineManager *m_engine = nullptr;
	DurianApiClient *m_api = nullptr;
	std::function<void()> m_onOpenWebGallery;

	OverlayCatalogModel *m_model = nullptr;
	OverlayFilterProxyModel *m_proxy = nullptr;

	QLabel *m_countBadge = nullptr;
	QLabel *m_emptyLabel = nullptr;
	QLineEdit *m_searchEdit = nullptr;
	QComboBox *m_packCombo = nullptr;
	QComboBox *m_kindCombo = nullptr;
	QVector<QPushButton *> m_orientBtns;

	QListView *m_gridView = nullptr;
	QPushButton *m_injectBtn = nullptr;
	QPushButton *m_modularBtn = nullptr;
	QPushButton *m_previewBtn = nullptr;

	QWidget *m_customPanel = nullptr;
	QLineEdit *m_customNameEdit = nullptr;
	QLineEdit *m_customUrlEdit = nullptr;
	QLabel *m_statusLabel = nullptr;
	QTimer *m_statusTimer = nullptr;
};

} // namespace durian
