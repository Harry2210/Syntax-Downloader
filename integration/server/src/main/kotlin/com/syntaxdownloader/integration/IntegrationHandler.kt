package com.syntaxdownloader.integration

import com.syntaxdownloader.integration.model.AddDownloadsFromIntegration
import com.syntaxdownloader.integration.model.ApiQueueModel
import com.syntaxdownloader.integration.model.NewDownloadTask

interface IntegrationHandler{
    /**
     * meant to be used by the browser / or when the app needs to use gui
     * the app gui should be involved
     */
    suspend fun addDownloadByGui(request: AddDownloadsFromIntegration)


    fun listQueues(): List<ApiQueueModel>

    /**
     * manually add download
     * all the necessary inputs provided by the cli/api
     * simply add the download using download system
     */
    suspend fun addDownload(task: NewDownloadTask): Long
}
