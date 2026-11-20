# Compilare e installare E46 Monitor su Android

L’APK va compilato dal progetto. Il telefono deve avere **Android 10 o successivo**.

## 1. Preparare il PC Windows

1. Installa [Android Studio](https://developer.android.com/studio). Nel suo **SDK Manager** installa **Android SDK Platform 35**, **Android SDK Build-Tools 34.0.0** e **Android SDK Platform-Tools**.
2. Installa un **JDK 17** e imposta la variabile d’ambiente `JAVA_HOME` sulla cartella del JDK. [Download Microsoft Build of OpenJDK](https://learn.microsoft.com/en-us/java/openjdk/download)
3. Scarica [Gradle 8.9](https://gradle.org/releases/) ed estrailo in `%USERPROFILE%\tools`. Il file da eseguire sarà `%USERPROFILE%\tools\gradle-8.9\bin\gradle.bat`.

## 2. Generare l’APK

Apri PowerShell ed esegui i comandi qui sotto. Se lo SDK Manager mostra un percorso diverso per l’SDK, usa quel percorso in `ANDROID_HOME`.

```powershell
Set-Location "$env:USERPROFILE\Documents\E46-ESP32"
$env:ANDROID_HOME = "$env:LOCALAPPDATA\Android\Sdk"
& "$env:USERPROFILE\tools\gradle-8.9\bin\gradle.bat" -p android :app:assembleDebug
```

Quando compare **BUILD SUCCESSFUL**, trovi l’APK in `android\app\build\outputs\apk\debug\app-debug.apk`.

## 3. Installare l’APK sul telefono

1. Attiva **Opzioni sviluppatore → Debug USB** sul telefono. Collegalo al PC con un cavo dati e accetta la richiesta di autorizzazione sul telefono.
2. Nella stessa finestra di PowerShell esegui i comandi seguenti. Verifica che `adb devices` mostri il telefono con stato `device` prima di installare l’APK.

```powershell
$adb = "$env:ANDROID_HOME\platform-tools\adb.exe"
& $adb devices
& $adb install -r ".\android\app\build\outputs\apk\debug\app-debug.apk"
```

Quando ADB mostra **Success**, apri **E46 Monitor** sul telefono. In **Impostazioni**, inserisci la password Wi-Fi mostrata dalla console dell’ESP32 e autorizza la connessione a **E46-Monitor**. [Guida ADB](https://developer.android.com/tools/adb)
