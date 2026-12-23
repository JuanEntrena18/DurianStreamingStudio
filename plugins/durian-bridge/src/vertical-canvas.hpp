/******************************************************************************
    Durian Streaming Studio — Native 9:16 Vertical Canvas (libobs obs_canvas_t)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#pragma once

#include <obs.h>
#include <obs-frontend-api.h>

#include <QObject>
#include <QString>

namespace durian {

enum class VerticalLayoutMode : int {
	CenterCrop = 0,  // Rellenar centro 9:16 (OBS_BOUNDS_SCALE_OUTER)
	FitLetterbox = 1, // Ajustar completo 16:9 (OBS_BOUNDS_SCALE_INNER)
	SplitCamTop = 2,  // Dividido: Webcam arriba (40%) + Escena abajo (60%)
};

class VerticalCanvasManager : public QObject {
	Q_OBJECT

public:
	explicit VerticalCanvasManager(QObject *parent = nullptr);
	~VerticalCanvasManager() override;

	bool ensureCanvasReady(QString *errorOut = nullptr);
	void shutdown();

	// Acquires (or creates) the shared 1080x1920 video encoder + audio encoder for vertical RTMP outputs
	bool acquireEncoders(obs_encoder_t **videoEncOut, obs_encoder_t **audioEncOut, QString *errorOut = nullptr);
	void releaseEncoderRef();

	void setLayoutMode(VerticalLayoutMode mode);
	VerticalLayoutMode layoutMode() const { return m_layoutMode; }

	void setBitrateKbps(int kbps);
	int bitrateKbps() const { return m_bitrateKbps; }

	QString activeEncoderId() const { return m_activeVideoEncoderId; }
	bool isCanvasActive() const { return m_canvas != nullptr; }

	void syncWithCurrentScene();

signals:
	void layoutChanged();

private:
	static void onFrontendEvent(enum obs_frontend_event event, void *data);
	QString pickBestH264EncoderId() const;
	void rebuildSceneItems();
	void releaseCanvasResources();

	obs_canvas_t *m_canvas = nullptr;
	obs_scene_t *m_scene = nullptr;
	obs_encoder_t *m_videoEncoder = nullptr;
	obs_encoder_t *m_audioEncoder = nullptr;
	int m_encoderUsers = 0;

	VerticalLayoutMode m_layoutMode = VerticalLayoutMode::CenterCrop;
	int m_bitrateKbps = 4500;
	QString m_activeVideoEncoderId;
	bool m_frontendHooked = false;
};

} // namespace durian
