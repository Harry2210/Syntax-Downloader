import buildlogic.createCompileSdkVersion

plugins {
    id(MyPlugins.kotlinMultiplatform)
    id(Plugins.Android.multiplatformLibrary)
    id(Plugins.Kotlin.serialization)
}
kotlin {
    jvm("desktop")
    android {
        namespace = "com.syntaxdownloader.updater"
        compileSdk {
            version = createCompileSdkVersion(libs.versions.androidCompileSdk)
        }
        minSdk = 26
    }
    sourceSets {
        commonMain.dependencies {
            implementation(libs.kotlin.serialization.json)
            api(libs.okhttp.okhttp)
            api(libs.kotlin.coroutines.core)
            implementation(project(":shared:utils"))
            implementation(libs.semver)
            implementation("com.syntaxdownloader.util:platform:1")
        }
        val desktopMain = getByName("desktopMain")
        desktopMain.dependencies {
            implementation(libs.jna.platform)
        }
    }
}
