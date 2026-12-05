package com.syntaxdownloader.shared.util.downloaderror.definederrors

import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.util.SizeAndSpeedUnitProvider
import com.syntaxdownloader.shared.util.convertPositiveSizeToHumanReadable
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorMapper
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorMapper.Companion.createErrorReason
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorReason
import com.syntaxdownloader.downloader.exception.FileChangedException
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.compose.asStringSourceWithARgs

object ChangedToWebPageDownloadErrorMapper : DownloadErrorMapper {
    override fun accept(throwable: Throwable): Boolean {
        return throwable is FileChangedException.GotAWebPage
    }

    override fun getReason(throwable: Throwable): DownloadErrorReason {
        return createErrorReason(
            title = Res.string.download_error_reason_changed_web_title.asStringSource().getString(),
            description = Res.string.download_error_reason_changed_web_description.asStringSource().getString(),
            suggestion = Res.string.download_error_reason_changed_web_suggestion.asStringSource().getString(),
            throwable = throwable,
        )
    }
}
