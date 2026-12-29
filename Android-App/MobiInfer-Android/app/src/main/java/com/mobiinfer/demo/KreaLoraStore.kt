package com.mobiinfer.demo

import android.content.Context
import java.io.File

/** Stores the Krea 2 LoRA selection in filesDir/lora_selected.txt (name<TAB>scale). */
object KreaLoraStore {
    const val DIR = "lora"
    const val FILE = "lora_selected.txt"
    fun loraDir(ctx: Context): File = File(ctx.filesDir, DIR).apply { mkdirs() }
    fun selectedFile(ctx: Context): File = File(ctx.filesDir, FILE)
    fun available(ctx: Context): List<File> =
        loraDir(ctx).listFiles { f -> f.isFile && f.name.endsWith(".safetensors", true) }
            ?.sortedBy { it.name.lowercase() } ?: emptyList()
    fun loadSelected(ctx: Context): LinkedHashMap<String, Float> {
        val out = LinkedHashMap<String, Float>()
        val f = selectedFile(ctx)
        if (!f.isFile) return out
        runCatching {
            f.readLines().forEach { line ->
                val tab = line.indexOf('\t')
                if (tab > 0) {
                    val name = line.substring(0, tab)
                    val scale = line.substring(tab + 1).toFloatOrNull() ?: 1f
                    if (name.isNotBlank() && !name.contains("..") && !name.contains('/')) out[name] = scale
                }
            }
        }
        return out
    }
    fun saveSelected(ctx: Context, map: Map<String, Float>) {
        val text = map.entries.joinToString("\n") { (name, scale) -> "$name\t$scale" }
        selectedFile(ctx).writeText(text)
    }
}
