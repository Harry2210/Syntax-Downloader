package com.syntaxdownloader.shared.util.downloaderror.definederrors

import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorMapper
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorMapper.Companion.createErrorReason
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorReason
import com.syntaxdownloader.downloader.exception.ServerPartIsNotTheSameAsWeExpectException
import com.syntaxdownloader.downloader.exception.ServerResumeSupportChangeException
import com.syntaxdownloader.util.compose.asStringSource

object ResumeSupportChangedDownloadErrorMapper : DownloadErrorMapper {
    override fun accept(throwable: Throwable): Boolean {
        return throwable is ServerResumeSupportChangeException
    }

    override fun getReason(throwable: Throwable): DownloadErrorReason {
        return createErrorReason(
            title = Res.string.download_error_reason_server_resume_change_title.asStringSource().getString(),
            description = Res.string.download_error_reason_server_resume_change_description.asStringSource()
                .getString(),
            suggestion = Res.string.download_error_reason_server_resume_change_suggestion.asStringSource().getString(),
            throwable = throwable,
        )
    }
}
