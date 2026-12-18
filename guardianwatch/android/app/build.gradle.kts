plugins {
    id("com.android.application")
    // START: FlutterFire Configuration
    id("com.google.gms.google-services")
    // END: FlutterFire Configuration
    // The Flutter Gradle Plugin must be applied after the Android and Kotlin Gradle plugins.
    id("dev.flutter.flutter-gradle-plugin")
}

android {
    namespace = "com.circum.guardianwatch"
    compileSdk = flutter.compileSdkVersion
    ndkVersion = flutter.ndkVersion

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
        isCoreLibraryDesugaringEnabled = true
    }

    defaultConfig {
        // TODO: Specify your own unique Application ID (https://developer.android.com/studio/build/application-id.html).
        applicationId = "com.circum.guardianwatch"
        // You can update the following values to match your application needs.
        // For more information, see: https://flutter.dev/to/review-gradle-config.
        minSdk = 26
        targetSdk = flutter.targetSdkVersion
        versionCode = flutter.versionCode
        versionName = flutter.versionName
        multiDexEnabled = true
    }

    // Without signing credentials Gradle produces unsigned release artifacts.
    val storePath = System.getenv("GW_KEYSTORE")
    if (!storePath.isNullOrBlank()) {
        val releaseKey = signingConfigs.create("guardianRelease") {
            storeFile = file(storePath)
            storePassword = requireNotNull(System.getenv("GW_STORE_PASSWORD"))
            keyAlias = requireNotNull(System.getenv("GW_KEY_ALIAS"))
            keyPassword = requireNotNull(System.getenv("GW_KEY_PASSWORD"))
        }
        buildTypes.getByName("release").signingConfig = releaseKey
    }
}

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
    }
}

flutter {
    source = "../.."
}

dependencies {    
    coreLibraryDesugaring("com.android.tools:desugar_jdk_libs:2.1.4")
}
