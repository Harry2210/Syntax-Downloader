package com.syntaxdownloader.desktop.utils.singleInstance

import com.syntaxdownloader.desktop.AppArguments
import com.syntaxdownloader.desktop.utils.AppInfo
import com.syntaxdownloader.desktop.utils.DetachedLauncher
import com.syntaxdownloader.util.execAndWait
import kotlinx.coroutines.delay
import kotlinx.coroutines.withTimeout
import java.io.File
import kotlin.time.Duration
import kotlin.time.Duration.Companion.milliseconds
import kotlin.time.Duration.Companion.seconds

private const val APP_START_TIMEOUT_MS = 60_000L
private const val APP_START_PROCESS_GRACE_MS = 10_000L

object EnsureAppIsAwake {
    suspend fun awakeTheApp(
        timeout: Long = APP_START_TIMEOUT_MS
    ) {
        if (awaitToBeReady()) {
            showApp()
            return
        }

        val executable = requireNotNull(AppInfo.cliExeFile) {
            "No executable file detected"
        }
        val result = execAndWait(
            arrayOf(
                executable,
                AppArguments.Commands.GUI,
                AppArguments.Commands.START_IF_NOT_STARTED
            ),
            timeout + APP_START_PROCESS_GRACE_MS,
        )

        if (!result) {
            error("Can't awake the app (process return non-zero code)")
        }
        if (!awaitToBeReady(timeout.milliseconds)) {
            error("Can't awake the app (its not ready)")
        }
        showApp()
    }

    private suspend fun showApp() {
        SingleInstanceManager.get().singleInstanceService().useService {
            it.showUserThatAppIsRunning()
        }
    }
}

object StartIfNotStartedCommand {


    suspend fun startAndWaitForRunIfNotRunning(
        howMuchWait: Long = APP_START_TIMEOUT_MS,
        initialDelay: Long = 0,
        eachTimeDelay: Long = 500L,
    ): AppStartResult {
        val deadLine = System.currentTimeMillis() + howMuchWait
        if (initialDelay > 0) {
            delay(initialDelay.milliseconds)
        }
        var firstLoop = true
        while (true) {
            val isReady: Boolean = awaitToBeReady()
//          println("isReady: $isReady")
            if (isReady) {
                return if (firstLoop) {
                    AppStartResult.AlreadyRunning
                } else {
                    AppStartResult.Started
                }
            }
            if (firstLoop) {
                startAppInAnotherProcess()
//              println("send start signal")
            }
            if (System.currentTimeMillis() >= deadLine) {
//            println("dead line reached")
                //deadline reached exiting now
                return AppStartResult.DeadlineReached
            }
            delay(eachTimeDelay.milliseconds)
            firstLoop = false
        }
    }

    private fun startAppInAnotherProcess() {
        val exeFile = requireNotNull(AppInfo.mainExeFile)

        DetachedLauncher.launch(
            File(exeFile)
        )
    }
}

sealed interface AppStartResult {
    data object Started : AppStartResult
    data object AlreadyRunning : AppStartResult
    data object DeadlineReached : AppStartResult

    fun isSuccessful(): Boolean {
        return this is Started || this is AlreadyRunning
    }
}

/**
 * tries to connect to single instance
 * - in case the app isn't running it quickly throws an exception
 * - otherwise waits until it becomes ready
 */

private suspend fun awaitToBeReady(
    timeout: Duration = 10.seconds
): Boolean {
    return runCatching {
        SingleInstanceManager.get().singleInstanceService().useService {
            withTimeout(timeout) {
                it.awaitReady()
            }
            true
        }
    }.getOrElse { false }
}
