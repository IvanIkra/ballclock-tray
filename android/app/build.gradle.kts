import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.kotlin.compose)
}

val repo = rootDir.parentFile
val clock = repo.resolve("firmware/clock")
// the page and the firmware built from this repository go into the APK
val generatedAssets = layout.buildDirectory.dir("generated/clockAssets")
val firmwareBin = clock.resolve(".pio/build/supermini_s3/firmware.bin")
val firmwareVersion = Regex("""kVersion\[] = "([^"]+)"""")
    .find(clock.resolve("src/main.cpp").readText())!!.groupValues[1]

// Release signing: from the environment (CI) or the repository's .env.
val dotEnv = repo.resolve(".env").takeIf { it.isFile }?.readLines().orEmpty()
    .filter { '=' in it && !it.startsWith("#") }
    .associate { it.substringBefore('=').trim() to it.substringAfter('=').trim() }
fun secret(name: String) = (System.getenv(name) ?: dotEnv[name]).orEmpty()

android {
    namespace = "app.ballclock"
    compileSdk = 36

    defaultConfig {
        applicationId = "app.ballclock"
        minSdk = 26
        targetSdk = 36
        versionName = firmwareVersion
        versionCode = firmwareVersion.split('.').fold(0) { all, part -> all * 100 + part.toInt() }
        buildConfigField("String", "FIRMWARE_VERSION", "\"$firmwareVersion\"")
    }

    signingConfigs {
        if (secret("BALLCLOCK_KEYSTORE").isNotEmpty()) {
            create("release") {
                storeFile = file(secret("BALLCLOCK_KEYSTORE"))
                storePassword = secret("BALLCLOCK_KEYSTORE_PASSWORD")
                keyAlias = secret("BALLCLOCK_KEY_ALIAS")
                keyPassword = secret("BALLCLOCK_KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.findByName("release")
        }
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    sourceSets["main"].assets.srcDir(generatedAssets)

    testOptions {
        unitTests.all { it.systemProperty("vectors", repo.resolve("tests/data/rpc_vectors.json").path) }
    }

    lint {
        abortOnError = true
        // versions are pinned on purpose; the page is the clock's own, English only
        disable += listOf("GradleDependency", "AndroidGradlePluginVersion", "NewerVersionAvailable", "OldTargetApi")
    }
}

kotlin {
    compilerOptions { jvmTarget.set(JvmTarget.JVM_17) }
}

val exportPage by tasks.registering(Exec::class) {
    val script = clock.resolve("scripts/export_page.py")
    val out = generatedAssets.get().file("page/index.html").asFile
    inputs.files(script, clock.resolve("src/page.h"), clock.resolve("mock/clock_mock.py"))
    outputs.file(out)
    commandLine("python3", script.path, out.path)
}

val bundleFirmware by tasks.registering {
    val from = firmwareBin
    val to = generatedAssets.get().file("firmware/firmware.bin").asFile
    inputs.files(from).optional()
    outputs.file(to).optional()
    outputs.upToDateWhen { false }
    doLast {
        if (from.isFile) {
            from.copyTo(to, overwrite = true)
        } else {
            to.delete()
            logger.warn("No firmware.bin: build it first (make firmware). The app cannot update the clock.")
        }
    }
}

tasks.named("preBuild") { dependsOn(exportPage, bundleFirmware) }

// a release without the firmware would leave the clock's updates out
tasks.matching { it.name == "preReleaseBuild" }.configureEach {
    val firmware = firmwareBin
    doFirst { check(firmware.isFile) { "No firmware.bin: run `make firmware` before a release build." } }
}

dependencies {
    implementation(libs.androidx.core)
    implementation(libs.androidx.activity)
    implementation(libs.androidx.lifecycle)
    implementation(libs.androidx.webkit)
    implementation(platform(libs.compose.bom))
    implementation(libs.compose.material3)
    implementation(libs.ble.ktx)
    testImplementation(libs.junit)
    testImplementation(libs.json)
}
