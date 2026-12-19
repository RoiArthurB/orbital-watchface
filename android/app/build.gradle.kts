plugins {
    id("com.android.application")
}

android {
    namespace = "io.github.roiarthurb.orbital"
    compileSdk = 37

    defaultConfig {
        applicationId = "io.github.roiarthurb.orbital"
        minSdk = 26
        targetSdk = 37
        versionCode = System.getenv("ORBITAL_VERSION_CODE")?.toIntOrNull() ?: 1
        versionName = System.getenv("ORBITAL_VERSION")?.removePrefix("v")?.ifEmpty { null } ?: "1.0.0"
    }

    val keystore = System.getenv("ORBITAL_KEYSTORE")?.let(::file)
    signingConfigs {
        if (keystore != null) create("release") {
            storeFile = keystore
            storePassword = System.getenv("ORBITAL_KEYSTORE_PASSWORD")
            keyAlias = System.getenv("ORBITAL_KEY_ALIAS")
            keyPassword = System.getenv("ORBITAL_KEYSTORE_PASSWORD")
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
            signingConfig = signingConfigs.getByName(if (keystore != null) "release" else "debug")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_21
        targetCompatibility = JavaVersion.VERSION_21
    }

    lint {
        abortOnError = true
    }
}
