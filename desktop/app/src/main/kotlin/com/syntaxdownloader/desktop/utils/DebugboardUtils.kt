package com.syntaxdownloader.desktop.utils
//
//import com.syntaxdownloader.debugboard.core.plugin.watcher.RemoveWatch
//import kotlinx.coroutines.CoroutineScope
//import kotlinx.coroutines.job
//
//fun RemoveWatch.inScope(scope: CoroutineScope) {
//    val removeWatch = this
//    scope.coroutineContext.job.invokeOnCompletion {
//        removeWatch()
//    }
//}