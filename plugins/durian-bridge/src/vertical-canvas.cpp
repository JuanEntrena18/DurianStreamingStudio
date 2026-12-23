/******************************************************************************
    Durian Streaming Studio — Native 9:16 Vertical Canvas (libobs obs_canvas_t)
    Copyright (C) 2026 Cyber Haute Couture
    License: GPL-2.0-or-later
******************************************************************************/

#include "vertical-canvas.hpp"

#include <QMetaObject>

#include <cstring>

namespace durian {

namespace {

constexpr uint32_t kVerticalWidth = 1080;
constexpr uint32_t kVerticalHeight = 1920;

struct CamProbe {
	obs_source_t *camSource = nullptr;
};

bool findWebcamCb(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
	auto *probe = static_cast<CamProbe *>(param);
	if (!probe || probe->camSource) return false;
	obs_source_t *src = obs_sceneitem_get_source(item);
	if (!src || !obs_sceneitem_visible(item)) return true;

	const char *id = obs_source_get_unversioned_id(src);
	if (id && (std::strcmp(id, "dshow_input") == 0 || std::strcmp(id, "av_capture_input") == 0 ||
		   std::strcmp(id, "v4l2_input") == 0)) {
		probe->camSource = obs_source_get_ref(src);
		return false;
	}
	return true;
}

} // namespace

VerticalCanvasManager::VerticalCanvasManager(QObject *parent) : QObject(parent)
{
	obs_frontend_add_event_callback(&VerticalCanvasManager::onFrontendEvent, this);
	m_frontendHooked = true;
}

VerticalCanvasManager::~VerticalCanvasManager()
{
	shutdown();
}

void VerticalCanvasManager::onFrontendEvent(enum obs_frontend_event event, void *data)
{
	auto *self = static_cast<VerticalCanvasManager *>(data);
	if (!self) return;
	if (event == OBS_FRONTEND_EVENT_SCENE_CHANGED || event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED) {
		QMetaObject::invokeMethod(self, [self]() { self->syncWithCurrentScene(); }, Qt::QueuedConnection);
	} else if (event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP) {
		self->releaseCanvasResources();
	} else if (event == OBS_FRONTEND_EVENT_EXIT) {
		self->shutdown();
	}
}

bool VerticalCanvasManager::ensureCanvasReady(QString *errorOut)
{
	if (m_canvas && m_scene && obs_canvas_has_video(m_canvas)) {
		syncWithCurrentScene();
		return true;
	}

	obs_video_info mainOvi{};
	if (!obs_get_video_info(&mainOvi)) {
		if (errorOut) *errorOut = QStringLiteral("No se pudo obtener la configuración de vídeo principal de OBS");
		return false;
	}

	obs_video_info vertOvi = mainOvi;
	vertOvi.base_width = kVerticalWidth;
	vertOvi.base_height = kVerticalHeight;
	vertOvi.output_width = kVerticalWidth;
	vertOvi.output_height = kVerticalHeight;

	m_canvas = obs_canvas_create_private("Durian Vertical 9:16", &vertOvi, EPHEMERAL | SCENE_REF);
	if (!m_canvas || !obs_canvas_has_video(m_canvas)) {
		if (m_canvas) {
			obs_canvas_release(m_canvas);
			m_canvas = nullptr;
		}
		if (errorOut) *errorOut = QStringLiteral("No se pudo inicializar el lienzo vertical 1080x1920 en libobs");
		return false;
	}

	m_scene = obs_canvas_scene_create(m_canvas, "Durian Vertical Scene");
	if (!m_scene) {
		obs_canvas_release(m_canvas);
		m_canvas = nullptr;
		if (errorOut) *errorOut = QStringLiteral("No se pudo crear la escena del lienzo vertical");
		return false;
	}

	obs_canvas_set_channel(m_canvas, 0, obs_scene_get_source(m_scene));
	syncWithCurrentScene();

	blog(LOG_INFO, "[durian-bridge] Native 9:16 vertical canvas initialized (%ux%u @ %u/%u fps)",
	     kVerticalWidth, kVerticalHeight, vertOvi.fps_num, vertOvi.fps_den);
	return true;
}

void VerticalCanvasManager::syncWithCurrentScene()
{
	if (!m_canvas || !m_scene) return;
	rebuildSceneItems();
}

void VerticalCanvasManager::rebuildSceneItems()
{
	if (!m_scene) return;

	// Clear existing items from vertical scene
	struct ClearList {
		std::vector<obs_sceneitem_t *> items;
	} clearList;
	obs_scene_enum_items(
		m_scene,
		[](obs_scene_t *, obs_sceneitem_t *item, void *param) -> bool {
			auto *cl = static_cast<ClearList *>(param);
			obs_sceneitem_addref(item);
			cl->items.push_back(item);
			return true;
		},
		&clearList);
	for (obs_sceneitem_t *it : clearList.items) {
		obs_sceneitem_remove(it);
		obs_sceneitem_release(it);
	}

	obs_source_t *curSceneSrc = obs_frontend_get_current_scene();
	if (!curSceneSrc) return;

	if (m_layoutMode == VerticalLayoutMode::SplitCamTop) {
		CamProbe camProbe;
		if (obs_scene_t *curScene = obs_scene_from_source(curSceneSrc)) {
			obs_scene_enum_items(curScene, &findWebcamCb, &camProbe);
		}

		if (camProbe.camSource) {
			// Top 40% (1080x768): Webcam scaled outer
			obs_sceneitem_t *camItem = obs_scene_add(m_scene, camProbe.camSource);
			if (camItem) {
				vec2 pos{0.0f, 0.0f};
				vec2 bounds{static_cast<float>(kVerticalWidth), 768.0f};
				obs_sceneitem_set_pos(camItem, &pos);
				obs_sceneitem_set_alignment(camItem, OBS_ALIGN_TOP | OBS_ALIGN_LEFT);
				obs_sceneitem_set_bounds_type(camItem, OBS_BOUNDS_SCALE_OUTER);
				obs_sceneitem_set_bounds_alignment(camItem, OBS_ALIGN_CENTER);
				obs_sceneitem_set_bounds(camItem, &bounds);
			}
			obs_source_release(camProbe.camSource);

			// Bottom 60% (1080x1152): Main scene
			obs_sceneitem_t *gameItem = obs_scene_add(m_scene, curSceneSrc);
			if (gameItem) {
				vec2 pos{0.0f, 768.0f};
				vec2 bounds{static_cast<float>(kVerticalWidth), 1152.0f};
				obs_sceneitem_set_pos(gameItem, &pos);
				obs_sceneitem_set_alignment(gameItem, OBS_ALIGN_TOP | OBS_ALIGN_LEFT);
				obs_sceneitem_set_bounds_type(gameItem, OBS_BOUNDS_SCALE_OUTER);
				obs_sceneitem_set_bounds_alignment(gameItem, OBS_ALIGN_CENTER);
				obs_sceneitem_set_bounds(gameItem, &bounds);
				obs_sceneitem_set_order(gameItem, OBS_ORDER_MOVE_BOTTOM);
			}
			obs_source_release(curSceneSrc);
			return;
		}
	}

	// Default CenterCrop (SCALE_OUTER) or FitLetterbox (SCALE_INNER)
	obs_sceneitem_t *item = obs_scene_add(m_scene, curSceneSrc);
	if (item) {
		vec2 pos{0.0f, 0.0f};
		vec2 bounds{static_cast<float>(kVerticalWidth), static_cast<float>(kVerticalHeight)};
		obs_sceneitem_set_pos(item, &pos);
		obs_sceneitem_set_alignment(item, OBS_ALIGN_TOP | OBS_ALIGN_LEFT);
		obs_sceneitem_set_bounds_type(item, m_layoutMode == VerticalLayoutMode::FitLetterbox
							    ? OBS_BOUNDS_SCALE_INNER
							    : OBS_BOUNDS_SCALE_OUTER);
		obs_sceneitem_set_bounds_alignment(item, OBS_ALIGN_CENTER);
		obs_sceneitem_set_bounds(item, &bounds);
	}

	obs_source_release(curSceneSrc);
}

QString VerticalCanvasManager::pickBestH264EncoderId() const
{
	static const char *kCandidates[] = {
		"obs_nvenc_h264_tex",
		"jim_nvenc",
		"h264_texture_amf",
		"obs_qsv11_v2",
		"obs_qsv11",
		"obs_x264",
	};
	for (const char *id : kCandidates) {
		if (obs_encoder_get_display_name(id) != nullptr) {
			return QString::fromLatin1(id);
		}
	}
	return QStringLiteral("obs_x264");
}

bool VerticalCanvasManager::acquireEncoders(obs_encoder_t **videoEncOut, obs_encoder_t **audioEncOut,
					    QString *errorOut)
{
	if (!ensureCanvasReady(errorOut)) {
		return false;
	}

	if (!m_videoEncoder) {
		const QString encId = pickBestH264EncoderId();
		obs_data_t *vSettings = obs_data_create();
		obs_data_set_string(vSettings, "rate_control", "CBR");
		obs_data_set_int(vSettings, "bitrate", m_bitrateKbps);
		obs_data_set_int(vSettings, "keyint_sec", 2);
		if (encId == "obs_x264") {
			obs_data_set_string(vSettings, "preset", "veryfast");
			obs_data_set_string(vSettings, "profile", "high");
		} else {
			obs_data_set_string(vSettings, "profile", "high");
		}

		m_videoEncoder = obs_video_encoder_create(encId.toUtf8().constData(), "durian_vertical_venc",
							  vSettings, nullptr);
		obs_data_release(vSettings);

		if (!m_videoEncoder) {
			if (errorOut) *errorOut = QStringLiteral("No se pudo crear el codificador vertical (%1)").arg(encId);
			return false;
		}
		obs_encoder_set_video(m_videoEncoder, obs_canvas_get_video(m_canvas));
		m_activeVideoEncoderId = encId;
		blog(LOG_INFO, "[durian-bridge] Created vertical 9:16 encoder: %s @ %d kbps",
		     qPrintable(encId), m_bitrateKbps);
	}

	if (!m_audioEncoder) {
		obs_data_t *aSettings = obs_data_create();
		obs_data_set_int(aSettings, "bitrate", 160);
		m_audioEncoder = obs_audio_encoder_create("ffmpeg_aac", "durian_vertical_aenc", aSettings, 0, nullptr);
		obs_data_release(aSettings);
		if (!m_audioEncoder) {
			if (errorOut) *errorOut = QStringLiteral("No se pudo crear el codificador de audio AAC vertical");
			return false;
		}
		obs_encoder_set_audio(m_audioEncoder, obs_get_audio());
	}

	++m_encoderUsers;
	if (videoEncOut) *videoEncOut = m_videoEncoder;
	if (audioEncOut) *audioEncOut = m_audioEncoder;
	return true;
}

void VerticalCanvasManager::releaseEncoderRef()
{
	if (m_encoderUsers > 0) --m_encoderUsers;
	if (m_encoderUsers == 0) {
		if (m_videoEncoder) {
			obs_encoder_release(m_videoEncoder);
			m_videoEncoder = nullptr;
		}
		if (m_audioEncoder) {
			obs_encoder_release(m_audioEncoder);
			m_audioEncoder = nullptr;
		}
	}
}

void VerticalCanvasManager::setLayoutMode(VerticalLayoutMode mode)
{
	if (m_layoutMode == mode) return;
	m_layoutMode = mode;
	syncWithCurrentScene();
	emit layoutChanged();
}

void VerticalCanvasManager::setBitrateKbps(int kbps)
{
	m_bitrateKbps = std::clamp(kbps, 1500, 12000);
	if (m_videoEncoder && !obs_encoder_active(m_videoEncoder)) {
		obs_data_t *s = obs_encoder_get_settings(m_videoEncoder);
		if (s) {
			obs_data_set_int(s, "bitrate", m_bitrateKbps);
			obs_encoder_update(m_videoEncoder, s);
			obs_data_release(s);
		}
	}
}

void VerticalCanvasManager::releaseCanvasResources()
{
	m_encoderUsers = 0;
	if (m_videoEncoder) {
		obs_encoder_release(m_videoEncoder);
		m_videoEncoder = nullptr;
	}
	if (m_audioEncoder) {
		obs_encoder_release(m_audioEncoder);
		m_audioEncoder = nullptr;
	}
	if (m_canvas) {
		obs_canvas_set_channel(m_canvas, 0, nullptr);
		if (m_scene) {
			obs_canvas_scene_remove(m_scene);
			obs_scene_release(m_scene);
			m_scene = nullptr;
		}
		obs_canvas_remove(m_canvas);
		obs_canvas_release(m_canvas);
		m_canvas = nullptr;
	}
}

void VerticalCanvasManager::shutdown()
{
	if (m_frontendHooked) {
		obs_frontend_remove_event_callback(&VerticalCanvasManager::onFrontendEvent, this);
		m_frontendHooked = false;
	}
	releaseCanvasResources();
}

} // namespace durian
