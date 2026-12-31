package com.bmw.f30telemetry.media

import android.content.ContentProvider
import android.content.ContentValues
import android.database.Cursor
import android.graphics.Bitmap
import android.net.Uri
import android.os.ParcelFileDescriptor
import com.bmw.f30telemetry.model.TelemetryRepository
import com.bmw.f30telemetry.ui.MSportCardRenderer
import java.io.ByteArrayOutputStream
import java.io.FileNotFoundException

/**
 * ContentProvider local (exported=false) que gera o card dinamico 512x512 do MSportCardRenderer
 * em memoria e entrega via pipe para o Coolwalk do Android Auto (METADATA_KEY_ALBUM_ART_URI).
 */
class TelemetryArtProvider : ContentProvider() {

    private val renderer = MSportCardRenderer(512)

    override fun onCreate(): Boolean = true

    override fun getType(uri: Uri): String = "image/png"

    override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
        val state = TelemetryRepository.currentState()
        val bmp = renderer.render(state)
        val baos = ByteArrayOutputStream(65536)
        bmp.compress(Bitmap.CompressFormat.PNG, 90, baos)
        bmp.recycle()
        val bytes = baos.toByteArray()

        val pipe = ParcelFileDescriptor.createPipe()
        val readSide = pipe[0]
        val writeSide = pipe[1]

        Thread({
            try {
                ParcelFileDescriptor.AutoCloseOutputStream(writeSide).use { out ->
                    out.write(bytes)
                    out.flush()
                }
            } catch (_: Exception) {
                try { writeSide.close() } catch (_: Exception) {}
            }
        }, "telemetry-art-pipe").start()

        return readSide
    }

    override fun query(u: Uri, p: Array<out String>?, s: String?, sa: Array<out String>?, so: String?): Cursor? = null
    override fun insert(uri: Uri, values: ContentValues?): Uri? = throw FileNotFoundException("Read-only")
    override fun delete(uri: Uri, selection: String?, selectionArgs: Array<out String>?): Int = 0
    override fun update(uri: Uri, values: ContentValues?, selection: String?, selectionArgs: Array<out String>?): Int = 0
}
