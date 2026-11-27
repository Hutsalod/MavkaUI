plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}
android {
    namespace = "studio.hutsalod.mavkaui"
    compileSdk = 34
    defaultConfig {
        applicationId = "studio.hutsalod.mavkaui"
        minSdk = 24
        targetSdk = 34
        versionCode = 1
        versionName = "0.1"
        ndk { abiFilters += listOf("arm64-v8a", "x86_64") }
        // Режим VM (типовий для android-run.sh): -PmavkaVm=true збирає справжню Машину Мавки в libmavkaui.so
        if (project.hasProperty("mavkaVm")) externalNativeBuild { cmake { arguments += "-DMAVKA_VM=ON" } }
    }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt") } }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    kotlinOptions { jvmTarget = "17" }
}
