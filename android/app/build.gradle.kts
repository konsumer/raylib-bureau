import groovy.json.JsonSlurper

plugins {
  id("com.android.application")
}

// the version is the one in deno.json
val config = JsonSlurper().parse(rootProject.file("../deno.json")) as Map<*, *>
val gameVersion = config["version"] as String
val gameVersionCode = gameVersion.split(".").fold(0) { code, part -> code * 100 + part.toInt() }

// CMakeLists.txt puts the UI and the assets in here
val gameFiles = layout.buildDirectory.dir("game").get().asFile

android {
  namespace = "com.example.raylibbureau"
  compileSdk = 36
  ndkVersion = "27.2.12479018"

  defaultConfig {
    applicationId = "com.example.raylibbureau"
    minSdk = 26
    targetSdk = 36
    versionCode = gameVersionCode
    versionName = gameVersion

    ndk {
      // the only one that Bureau builds its JS engine for
      abiFilters += "arm64-v8a"
    }

    externalNativeBuild {
      cmake {
        arguments += listOf(
          "-DCMAKE_BUILD_TYPE=Release",
          "-DANDROID_STL=c++_static",
          "-DGAME_DIR=$gameFiles"
        )
        targets += listOf("game", "ui", "game_assets")
      }
    }
  }

  // the same CMake project that the desktop and the web use
  externalNativeBuild {
    cmake {
      path = file("../../CMakeLists.txt")
      version = "3.31.6"
    }
  }

  buildTypes {
    release {
      isMinifyEnabled = false
      // there is no keystore here, so the debug key signs it, and it installs. A store needs your own
      signingConfig = signingConfigs.getByName("debug")
    }
  }

  compileOptions {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
  }

  sourceSets["main"].assets.srcDir(gameFiles)
}

// the files are only there once CMake has run
tasks.configureEach {
  if (name.startsWith("merge") && name.endsWith("Assets")) {
    val variant = name.removePrefix("merge").removeSuffix("Assets")
    dependsOn("externalNativeBuild$variant")
  }
}
