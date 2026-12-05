import buildlogic.createCompileSdkVersion
import buildlogic.versioning.getAppDataDirName
import buildlogic.versioning.getAppName
import buildlogic.versioning.getAppVersionString
import buildlogic.versioning.getApplicationPackageName
import buildlogic.versioning.getPrettifiedAppName


plugins {
    id(MyPlugins.kotlinMultiplatform)
    id(MyPlugins.composeBase)
    id(Plugins.Kotlin.serialization)
    id(Plugins.Android.multiplatformLibrary)
    id(Plugins.buildConfig)
    id(Plugins.ksp)
}
kotlin {
    jvm("desktop")
    android {
        compileSdk {
            version = createCompileSdkVersion(libs.versions.androidCompileSdk)
        }
        namespace = "com.syntaxdownloader.shared"
        minSdk = 26
    }
    sourceSets {
        commonMain.dependencies {
            api(libs.compose.runtime)
            api(libs.compose.foundation)
            api(libs.compose.ui)

            api(project(":downloader:core"))
            api(project(":downloader:monitor"))

            api(project(":shared:config"))
            api(project(":shared:utils"))
            api(project(":shared:compose-utils"))
            api(project(":shared:resources"))
            api(project(":shared:auto-start"))
            api(project(":shared:updater"))

            api(libs.kotlin.coroutines.core)
            api(libs.kotlin.serialization.json)

            api(libs.decompose)
            api(libs.essenty.lifecycleCoroutines)
            api(libs.koin.core)

            api(libs.androidx.datastore)

            implementation(libs.okhttp.dnsoverhttps)

            implementation(libs.kotlinFileWatcher)

            //because we don't have material design, but we use ripple effect
            implementation(libs.compose.material.rippleEffect)

            api(libs.schemakt)

            // multiplatform scrollbars
            api(libs.fastscroller.core)
            api(libs.markdownRenderer.core)
            api(libs.compose.reorderable)
            api(libs.qrose.qr)
        }
        androidMain {
            dependencies {
                api(libs.androidx.core.ktx)
                api(libs.androidx.activity.compose)
            }
        }
        val androidMain = getByName("androidMain")
        val desktopMain = getByName("desktopMain")
        desktopMain.dependencies {
            implementation(libs.nucleus.darkmodeDetector)
        }
    }
}


dependencies {
    add("kspAndroid", libs.arrow.opticKsp)
    add("kspDesktop", libs.arrow.opticKsp)
}

// generate a file with these constants
buildConfig {
    packageName = "com.syntaxdownloader.shared"
    buildConfigField(
        "PACKAGE_NAME",
        provider {
            getApplicationPackageName()
        }
    )
    buildConfigField(
        "APP_DISPLAY_NAME",
        provider { getPrettifiedAppName() }
    )
    buildConfigField(
        "DATA_DIR_NAME",
        provider { getAppDataDirName() }
    )
    buildConfigField(
        "APP_VERSION",
        provider { getAppVersionString() }
    )
    buildConfigField(
        "APP_NAME",
        provider { getAppName() }
    )
    buildConfigField(
        "PROJECT_WEBSITE",
        provider {
            ""
        }
    )
    buildConfigField(
        "PROJECT_SOURCE_CODE",
        provider {
            ""
        }
    )
    buildConfigField(
        "DONATE_LINK",
        provider {
            ""
        }
    )
    buildConfigField(
        "PROJECT_GITHUB_OWNER",
        provider {
            ""
        }
    )
    buildConfigField(
        "PROJECT_GITHUB_REPO",
        provider {
            ""
        }
    )
    buildConfigField(
        "UPDATE_GIST_ID",
        provider {
            "17580e6406468d657cc324aaeae1359f"
        }
    )
    buildConfigField(
        "PROJECT_TRANSLATIONS",
        provider {
            ""
        }
    )
    buildConfigField(
        "INTEGRATION_CHROME_LINK",
        provider {
            ""
        }
    )
    buildConfigField(
        "INTEGRATION_FIREFOX_LINK",
        provider {
            ""
        }
    )
    buildConfigField(
        "INTEGRATION_FIREFOX_EXTENSION_ID",
        provider {
            "syntax-downloader@example.com"
        }
    )
    buildConfigField(
        "INTEGRATION_CHROME_EXTENSION_ID",
        provider {
            "chrome-extension://jehelaanjinobljjfcblnhoccgjleamk/"
        }
    )
    buildConfigField(
        "INTEGRATION_EDGE_EXTENSION_ID",
        provider {
            "chrome-extension://jaklgbecoeeeapglckfcidkenmmfhhpk/"
        }
    )
    buildConfigField(
        "TELEGRAM_GROUP",
        provider {
            ""
        }
    )
    buildConfigField(
        "TELEGRAM_CHANNEL",
        provider {
            ""
        }
    )
}
