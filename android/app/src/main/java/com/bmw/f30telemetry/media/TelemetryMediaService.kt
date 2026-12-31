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
 * MediaBrowserServiceCompat para exibir o Card Coolwalk M Sport ao lado do Waze/Google Maps.
 * REGRA CRITICA: ZERO AudioFocus! Nunca solicita foco de audio nem toca silencio,
 * preservando 100% da musica no Spotify / Deezer / YouTube Music / Radio FM da BMW.
 */
class TelemetryMediaService : MediaBrowserServiceCompat() {

    companion object {
        private const val ROOT_ID = "bmw_m_telemetry_root"
        private const val ITEM_LIVE_CARD = "bmw_m_live_card"
        private const val ART_REFRESH_MS = 350L
    }

    private lateinit var mediaSession: MediaSessionCompat
    private val serviceScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var lastArtPushMs = 0L
    private var artSerial = 0L

    override fun onCreate() {
        super.onCreate()
        mediaSession = MediaSessionCompat(this, "BmwMTelemetrySession").apply {
            setCallback(object : MediaSessionCompat.Callback() {
                override fun onPlay() {
                    // Nao solicita AudioFocus; apenas alterna foco de telemetria
                    publishState(TelemetryRepository.currentState(), forceArt = true)
                }

                override fun onSkipToNext() {
                    TelemetryRepository.setCockpitFocus(true)
                }

                override fun onSkipToPrevious() {
                    TelemetryRepository.setCockpitFocus(false)
                }
            })
            isActive = true
        }
        sessionToken = mediaSession.sessionToken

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

        val title = String.format(Locale.US, "%d cv  ·  %d Nm  ·  %s", st.powerCv, st.torqueNm, st.gearLabel)
        val oilStr = st.oilTempC?.let { String.format(Locale.US, "Oleo %d C", it) } ?: "Oleo --"
        val consStr = if (st.avgConsKmL > 0f) String.format(Locale.US, "%.1f km/L", st.avgConsKmL) else "-- km/L"
        val subtitle = "${st.drivingMode.label}  ·  $oilStr  ·  $consStr"

        val metadata = MediaMetadataCompat.Builder()
            .putString(MediaMetadataCompat.METADATA_KEY_MEDIA_ID, ITEM_LIVE_CARD)
            .putString(MediaMetadataCompat.METADATA_KEY_TITLE, title)
            .putString(MediaMetadataCompat.METADATA_KEY_ARTIST, subtitle)
            .putString(MediaMetadataCompat.METADATA_KEY_ALBUM, "BMW 320i F30 · N20")
            .putString(MediaMetadataCompat.METADATA_KEY_ALBUM_ART_URI, artUri.toString())
            .build()
        mediaSession.setMetadata(metadata)

        val pbState = PlaybackStateCompat.Builder()
            .setActions(
                PlaybackStateCompat.ACTION_PLAY or
                    PlaybackStateCompat.ACTION_SKIP_TO_NEXT or
                    PlaybackStateCompat.ACTION_SKIP_TO_PREVIOUS
            )
            .setState(PlaybackStateCompat.STATE_PAUSED, 0L, 0f)
            .build()
        mediaSession.setPlaybackState(pbState)
    }

    override fun onGetRoot(clientPackageName: String, clientUid: Int, rootHints: Bundle?): BrowserRoot {
        return BrowserRoot(ROOT_ID, null)
    }

    override fun onLoadChildren(parentId: String, result: Result<MutableList<MediaBrowserCompat.MediaItem>>) {
        val desc = MediaDescriptionCompat.Builder()
            .setMediaId(ITEM_LIVE_CARD)
            .setTitle("///M Telemetry · F30 N20")
            .setSubtitle("Potencia, Torque, Oleo e Modo de Conducao (ZERO AudioFocus)")
            .build()
        result.sendResult(mutableListOf(MediaBrowserCompat.MediaItem(desc, MediaBrowserCompat.MediaItem.FLAG_PLAYABLE)))
    }

    override fun onDestroy() {
        serviceScope.cancel()
        mediaSession.isActive = false
        mediaSession.release()
        super.onDestroy()
    }
}
