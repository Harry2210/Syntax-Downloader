package com.syntaxdownloader.github

import com.syntaxdownloader.util.await
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import okhttp3.OkHttpClient
import okhttp3.Request

@Serializable
data class UpdateManifest(
    @SerialName("version")
    val version: String,
    @SerialName("name")
    val name: String,
    @SerialName("download_url")
    val downloadUrl: String,
)

class GithubApi(
    private val gistId: String,
    private val client: OkHttpClient,
) {
    val json = Json {
        ignoreUnknownKeys = true
    }

    suspend fun getUpdateManifest(): UpdateManifest {
        val response = client.newCall(
            Request.Builder()
                .url("https://api.github.com/gists/${gistId}")
                .build()
        ).await()
        response.use {
            if (!response.isSuccessful) {
                error(response.message)
            }
            val gist = json.decodeFromString<GistResponse>(
                requireNotNull(response.body) {
                    "response.body is null"
                }.string()
            )
            val releaseContent = requireNotNull(gist.files["syntax-downloader-release.json"]) {
                "The update Gist does not contain syntax-downloader-release.json"
            }.content
            return json.decodeFromString<UpdateManifest>(releaseContent)
        }
    }
}

@Serializable
private data class GistResponse(
    val files: Map<String, GistFile>,
)

@Serializable
private data class GistFile(
    val content: String,
)
