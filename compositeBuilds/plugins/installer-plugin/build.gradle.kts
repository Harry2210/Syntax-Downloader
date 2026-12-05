plugins {
    `kotlin-dsl`
}
repositories {
    mavenCentral()
}
version = 1
group = "com.syntaxdownloader.plugin"
dependencies {
    implementation("com.syntaxdownloader.util:platform:1")
    implementation(libs.handlebarsJava)
}
gradlePlugin {
    plugins {
        create("installer-plugin") {
            id = "com.syntaxdownloader.installer-plugin"
            implementationClass = "com.syntaxdownloader.installer.InstallerPlugin"
        }
    }
}
