# Compilare e installare E46 Monitor su Android

Il progetto `android/` usa Kotlin e Jetpack Compose. Il telefono deve avere **Android 10 o successivo**. Per l’ultimo esito di build e collaudo vedi [Stato ed evidenze](STATO_E_VERIFICHE.md).

## Preparare Windows

1. Installa Android Studio. Nel suo **SDK Manager** installa **Android SDK Platform 35**, **Android SDK Build-Tools 34.0.0** e **Android SDK Platform-Tools**. [Android Studio](https://developer.android.com/studio)
2. Installa un **JDK 17** e imposta `JAVA_HOME` sulla cartella del JDK. [Microsoft Build of OpenJDK](https://learn.microsoft.com/en-us/java/openjdk/download)
3. Estrai **Gradle 8.9** in `%USERPROFILE%\tools`. Il comando sarà in `%USERPROFILE%\tools\gradle-8.9\bin\gradle.bat`. [Distribuzioni Gradle](https://gradle.org/releases/)

## Generare l’APK

Apri PowerShell e raggiungi la radice del progetto. Adatta `ANDROID_HOME` al percorso indicato nello SDK Manager.

```powershell
Set-Location "$env:USERPROFILE\Documents\E46-ESP32"
$env:ANDROID_HOME = "$env:LOCALAPPDATA\Android\Sdk"
& "$env:USERPROFILE\tools\gradle-8.9\bin\gradle.bat" -p android :app:assembleDebug :app:testDebugUnitTest
```

Dopo **BUILD SUCCESSFUL**, l’APK è in `android\app\build\outputs\apk\debug\app-debug.apk`.

## Installare e provare

Attiva **Debug USB** nelle opzioni sviluppatore, collega un cavo dati e accetta l’autorizzazione sul telefono. Verifica che il dispositivo appaia con stato `device`. [Guida ADB](https://developer.android.com/tools/adb)

```powershell
$adb = "$env:ANDROID_HOME\platform-tools\adb.exe"
& $adb devices
& $adb install -r ".\android\app\build\outputs\apk\debug\app-debug.apk"
```

Apri **E46 Monitor**, inserisci in **Impostazioni** la password Wi-Fi mostrata sulla console dell’ESP32 e autorizza **E46-Monitor**. [Avvio del monitor Wi-Fi](GUIDA_UTENTE.md#dashboard-wi-fi-e-viaggi-sulla-scheda)

1. Da **Stato**, premi **Avvia** con l’interfaccia pronta e verifica l’arrivo dei dati in **Live**. Disconnetti e ricollega il telefono con l’ESP32 acceso e controlla che il grafico riprenda senza ripetere i campioni.
2. Torna in **Stato** e premi **Stop**. In **Viaggi**, usa **Sincronizza** e controlla che il viaggio compaia nell’archivio.
3. Disconnetti il telefono e apri il viaggio. Prova a esportarlo in CSV e HTML. Ruota il telefono mentre è aperta la scelta del file e verifica che l’esportazione si completi.
4. Da **Diagnostica**, apri un log e verifica la condivisione del file `.log`.
