pluginManagement {
    repositories {
        // China mirrors first (Aliyun) to avoid SSL peer reset on direct
        // mavenCentral/google. On CI (GitHub-hosted runners) the Aliyun
        // mirrors answer 502, so put the official repositories first there.
        if (System.getenv("CI") == "true") {
            google {
                content {
                    includeGroupByRegex("com\\.android.*")
                    includeGroupByRegex("com\\.google.*")
                    includeGroupByRegex("androidx.*")
                }
            }
            mavenCentral()
            gradlePluginPortal()
        }
        maven { url = uri("https://maven.aliyun.com/repository/google") }
        maven { url = uri("https://maven.aliyun.com/repository/public") }
        maven { url = uri("https://maven.aliyun.com/repository/gradle-plugin") }
        if (System.getenv("CI") != "true") {
            google {
                content {
                    includeGroupByRegex("com\\.android.*")
                    includeGroupByRegex("com\\.google.*")
                    includeGroupByRegex("androidx.*")
                }
            }
            mavenCentral()
            gradlePluginPortal()
        }
    }
}
plugins {
    id("org.gradle.toolchains.foojay-resolver-convention") version "1.0.0"
}
dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        // China mirrors first; original sources kept as fallback.
        // On CI the Aliyun mirrors return 502, so query the official repos first.
        if (System.getenv("CI") == "true") {
            google()
            mavenCentral()
        }
        maven { url = uri("https://maven.aliyun.com/repository/google") }
        maven { url = uri("https://maven.aliyun.com/repository/public") }
        if (System.getenv("CI") != "true") {
            google()
            mavenCentral()
        }
    }
}

rootProject.name = "MobiInfer-Android"
include(":app")
