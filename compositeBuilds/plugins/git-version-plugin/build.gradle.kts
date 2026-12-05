plugins {
    `kotlin-dsl`
}
repositories {
    mavenCentral()
}
version = 1
group = "com.syntaxdownloader.plugin"
dependencies {
    implementation(libs.semver)
    implementation(libs.jgit)
}
gradlePlugin {
    plugins {
        create("git-version-plugin") {
            id = "com.syntaxdownloader.git-version-plugin"
            implementationClass = "com.syntaxdownloader.git_version.GitVersionPlugin"
        }
    }
}