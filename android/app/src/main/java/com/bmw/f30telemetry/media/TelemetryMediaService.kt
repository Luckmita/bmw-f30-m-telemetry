package com.bmw.f30telemetry.media

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.support.v4.media.MediaBrowserCompat
import android.support.v4.media.MediaDescriptionCompat
import android.support.v4.media.MediaMetadataCompat
import android.support.v4.media.session.MediaSessionCompat
import android.support.v4.media.session.PlaybackStateCompat
import androidx.media.MediaBrowserServiceCompat
import com.bmw.f30telemetry.model.DisplayMode
import com.bmw.f30telemetry.model.TelemetryRepository
import com.bmw.f30telemetry.model.TelemetryState
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.launch
import java.util.Locale

/**
 * MediaBrowserServiceCompat puro (<uses name="media" />, identico ao Spotify!).
 * REGRA CRITICA: ZERO AudioFocus! Nunca solicita AudioManager.requestAudioFocus() nem toca AudioTrack,
 * preservando 100% da musica no Spotify / Deezer / YouTube Music / Radio FM da BMW.
 */
class TelemetryMediaService : MediaBrowserServiceCompat() {

    companion object {
        private const val ROOT_ID = "bmw_m_telemetry_root"
        private const val TAB_COCKPIT = "bmw_m_tab_cockpit"
        private const val TAB_MODES = "bmw_m_tab_modes"
        private const val ITEM_LIVE_CARD = "bmw_m_live_card"
        private const val ITEM_PAGE_1 = "bmw_m_page_1"
        private const val ITEM_PAGE_2 = "bmw_m_page_2"
        private const val ITEM_PAGE_3 = "bmw_m_page_3"
        private const val ITEM_MODE_SPLIT = "bmw_m_mode_split"
        private const val ITEM_MODE_PILL = "bmw_m_mode_pill"
        private const val ITEM_MODE_FULL = "bmw_m_mode_full"
        private const val ITEM_MODE_OFF = "bmw_m_mode_off"
        private const val CONTENT_STYLE_SUPPORTED = "android.media.browse.CONTENT_STYLE_SUPPORTED"
        private const val CONTENT_STYLE_BROWSABLE_HINT = "android.media.browse.CONTENT_STYLE_BROWSABLE_HINT"
        private const val CONTENT_STYLE_PLAYABLE_HINT = "android.media.browse.CONTENT_STYLE_PLAYABLE_HINT"
        private const val CONTENT_STYLE_LIST_ITEM_HINT_VALUE = 1
        private const val ART_REFRESH_MS = 350L
    }

    private lateinit var mediaSession: MediaSessionCompat
    private val serviceScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var lastArtPushMs = 0L
    private var artSerial = 0L
    private var curPage = 0

    override fun onCreate() {
        super.onCreate()
        mediaSession = MediaSessionCompat(this, "BmwMTelemetrySession").apply {
            setCallback(object : MediaSessionCompat.Callback() {
                override fun onPlay() {
                    // Zero AudioFocus: apenas atualiza o card dinamico Coolwalk
                    publishState(TelemetryRepository.currentState(), forceArt = true)
                }

                override fun onPause() {
                    publishState(TelemetryRepository.currentState(), forceArt = true)
                }

                override fun onPlayFromMediaId(mediaId: String?, extras: Bundle?) {
                    when (mediaId) {
                        ITEM_PAGE_1 -> {
                            curPage = 0
                            TelemetryRepository.setCockpitPage(0, 0)
                            TelemetryRepository.setDisplayMode(DisplayMode.FULL_COCKPIT)
                        }
                        ITEM_PAGE_2 -> {
                            curPage = 1
                            TelemetryRepository.setCockpitPage(1, 0)
                            TelemetryRepository.setDisplayMode(DisplayMode.FULL_COCKPIT)
                        }
                        ITEM_PAGE_3 -> {
                            curPage = 2
                            TelemetryRepository.setCockpitPage(2, 0)
                            TelemetryRepository.setDisplayMode(DisplayMode.FULL_COCKPIT)
                        }
                        ITEM_MODE_SPLIT -> TelemetryRepository.setDisplayMode(DisplayMode.SPLIT_SCREEN)
                        ITEM_MODE_PILL -> TelemetryRepository.setDisplayMode(DisplayMode.HUD_PILL)
                        ITEM_MODE_FULL -> TelemetryRepository.setDisplayMode(DisplayMode.FULL_COCKPIT)
                        ITEM_MODE_OFF -> TelemetryRepository.setDisplayMode(DisplayMode.OFF)
                    }
                    publishState(TelemetryRepository.currentState(), forceArt = true)
                }

                override fun onSkipToNext() {
                    curPage = (curPage + 1) % 3
                    TelemetryRepository.setCockpitPage(curPage, 0)
                }

                override fun onSkipToPrevious() {
                    curPage = (curPage + 2) % 3
                    TelemetryRepository.setCockpitPage(curPage, 0)
                }

                override fun onPlayFromSearch(query: String?, extras: Bundle?) {
                    // Zero AudioFocus: apenas atualiza o estado Coolwalk
                    publishState(TelemetryRepository.currentState(), forceArt = true)
                }
            })
            isActive = true
        }
        sessionToken = mediaSession.sessionToken
        publishState(TelemetryRepository.currentState(), forceArt = true)

        serviceScope.launch {
            TelemetryRepository.state.collectLatest { st ->
                publishState(st, forceArt = false)
            }
        }
    }

    private fun publishState(st: TelemetryState, forceArt: Boolean) {
        val now = System.currentTimeMillis()
        if (!forceArt && (now - lastArtPushMs) < ART_REFRESH_MS) return
        lastArtPushMs = now
        val serial = ++artSerial

        val artUri = Uri.parse("content://${packageName}.art/card/$serial.png")
        grantUriPermission("com.google.android.projection.gearhead", artUri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
        grantUriPermission("com.google.android.gms", artUri, Intent.FLAG_GRANT_READ_URI_PERMISSION)

        val title = String.format(Locale.US, "%d cv  ·  %d Nm  ·  %s", st.powerCv, st.torqueNm, st.gearLabel)
        val oilStr = st.oilTempC?.let { String.format(Locale.US, "Oleo %d C", it) } ?: "Oleo --"
        val consStr = if (st.avgConsKmL > 0f) String.format(Locale.US, "%.1f km/L", st.avgConsKmL) else "-- km/L"
        val subtitle = "${st.drivingMode.label}  ·  $oilStr  ·  $consStr"

        val metadata = MediaMetadataCompat.Builder()
            .putString(MediaMetadataCompat.METADATA_KEY_MEDIA_ID, ITEM_LIVE_CARD)
            .putString(MediaMetadataCompat.METADATA_KEY_TITLE, title)
            .putString(MediaMetadataCompat.METADATA_KEY_ARTIST, subtitle)
            .putString(MediaMetadataCompat.METADATA_KEY_ALBUM, "BMW 320i F30 · N20")
            .putString(MediaMetadataCompat.METADATA_KEY_DISPLAY_TITLE, title)
            .putString(MediaMetadataCompat.METADATA_KEY_DISPLAY_SUBTITLE, subtitle)
            .putString(MediaMetadataCompat.METADATA_KEY_ALBUM_ART_URI, artUri.toString())
            .putString(MediaMetadataCompat.METADATA_KEY_DISPLAY_ICON_URI, artUri.toString())
            .build()
        mediaSession.setMetadata(metadata)

        val pbState = PlaybackStateCompat.Builder()
            .setActions(
                PlaybackStateCompat.ACTION_PLAY or
                    PlaybackStateCompat.ACTION_PAUSE or
                    PlaybackStateCompat.ACTION_PLAY_FROM_MEDIA_ID or
                    PlaybackStateCompat.ACTION_PLAY_FROM_SEARCH or
                    PlaybackStateCompat.ACTION_SKIP_TO_NEXT or
                    PlaybackStateCompat.ACTION_SKIP_TO_PREVIOUS
            )
            .setState(PlaybackStateCompat.STATE_PLAYING, PlaybackStateCompat.PLAYBACK_POSITION_UNKNOWN, 0f)
            .build()
        mediaSession.setPlaybackState(pbState)
    }

    override fun onGetRoot(clientPackageName: String, clientUid: Int, rootHints: Bundle?): BrowserRoot {
        val extras = Bundle().apply {
            putBoolean(CONTENT_STYLE_SUPPORTED, true)
            putInt(CONTENT_STYLE_BROWSABLE_HINT, CONTENT_STYLE_LIST_ITEM_HINT_VALUE)
            putInt(CONTENT_STYLE_PLAYABLE_HINT, CONTENT_STYLE_LIST_ITEM_HINT_VALUE)
        }
        return BrowserRoot(ROOT_ID, extras)
    }

    private fun browsableTab(id: String, title: String, subtitle: String): MediaBrowserCompat.MediaItem {
        val desc = MediaDescriptionCompat.Builder()
            .setMediaId(id)
            .setTitle(title)
            .setSubtitle(subtitle)
            .build()
        return MediaBrowserCompat.MediaItem(desc, MediaBrowserCompat.MediaItem.FLAG_BROWSABLE)
    }

    private fun item(id: String, title: String, subtitle: String): MediaBrowserCompat.MediaItem {
        val desc = MediaDescriptionCompat.Builder()
            .setMediaId(id)
            .setTitle(title)
            .setSubtitle(subtitle)
            .build()
        return MediaBrowserCompat.MediaItem(desc, MediaBrowserCompat.MediaItem.FLAG_PLAYABLE)
    }

    override fun onLoadChildren(parentId: String, result: Result<MutableList<MediaBrowserCompat.MediaItem>>) {
        val items = when (parentId) {
            ROOT_ID -> mutableListOf(
                browsableTab(TAB_COCKPIT, "Cockpit M", "Card ao vivo e paginas 1, 2 e 3"),
                browsableTab(TAB_MODES, "Modos Tela BMW", "Pilula, Split, Tela Cheia e Ocultar")
            )
            TAB_COCKPIT -> mutableListOf(
                item(ITEM_LIVE_CARD, "///M Telemetry · Card Ao Vivo", "Potencia, Torque, Oleo e Modo (ZERO AudioFocus)"),
                item(ITEM_PAGE_1, "Cockpit · 1 Performance", "RPM, Marcha, Potencia, Torque e Boost"),
                item(ITEM_PAGE_2, "Cockpit · 2 Chassi & Motor", "Pneus, G-Meter, Tanque e Bateria"),
                item(ITEM_PAGE_3, "Cockpit · 3 Diagnostico N20", "Saude, Alertas e Picos da Sessao")
            )
            TAB_MODES -> mutableListOf(
                item(ITEM_MODE_PILL, "Modo Pilula HUD", "Barra compacta no canto superior direito"),
                item(ITEM_MODE_SPLIT, "Modo Split-Screen (244x480)", "Lateral direita dedicada"),
                item(ITEM_MODE_FULL, "Modo Tela Cheia", "Cockpit M opaco 100%"),
                item(ITEM_MODE_OFF, "Ocultar Overlay BMW", "Limpar Surface 1285")
            )
            else -> mutableListOf()
        }
        result.sendResult(items)
    }

    override fun onDestroy() {
        serviceScope.cancel()
        mediaSession.isActive = false
        mediaSession.release()
        super.onDestroy()
    }
}
