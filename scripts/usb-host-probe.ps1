param(
    [switch]$Upload,
    [string]$Port = 'COM5',
    [switch]$RestoreMain,
    [switch]$EnumerationOnly,
    [switch]$Ms42Read,
    [switch]$Ms42Monitor,
    [switch]$Ms42Wifi,
    [switch]$DigitDemo,
    [switch]$OledDemo
)
$ErrorActionPreference = 'Stop'
if (([int]$RestoreMain.IsPresent + [int]$EnumerationOnly.IsPresent + [int]$Ms42Read.IsPresent + [int]$Ms42Monitor.IsPresent + [int]$DigitDemo.IsPresent + [int]$Ms42Wifi.IsPresent + [int]$OledDemo.IsPresent) -gt 1) { throw 'RestoreMain, EnumerationOnly, Ms42Read, Ms42Monitor, Ms42Wifi, DigitDemo and OledDemo are mutually exclusive.' }
$projectRoot = Split-Path -Parent $PSScriptRoot
$venvPython = Join-Path $projectRoot '.tools\venv\Scripts\python.exe'
$oldCore = $env:PLATFORMIO_CORE_DIR
$oldBuild = $env:PLATFORMIO_BUILD_DIR
Push-Location -LiteralPath $projectRoot
try {
    # Separate Windows binaries/caches from the Linux installation in .platformio.
    $env:PLATFORMIO_CORE_DIR = Join-Path $projectRoot '.platformio-windows'
    $env:PLATFORMIO_BUILD_DIR = Join-Path $projectRoot '.pio-windows\build'
    if (-not (Test-Path -LiteralPath $venvPython)) {
        & python -m venv (Join-Path $projectRoot '.tools\venv')
        if ($LASTEXITCODE -ne 0) { throw 'Cannot create the local Python environment.' }
    }
    & $venvPython -c "import importlib.util, sys; sys.exit(0 if importlib.util.find_spec('platformio') else 1)"
    if ($LASTEXITCODE -ne 0) {
        & $venvPython -m pip install --disable-pip-version-check --no-cache-dir 'platformio>=6,<7'
        if ($LASTEXITCODE -ne 0) { throw 'PlatformIO installation failed. Internet access is required.' }
    }
    $buildEnvironment = if ($RestoreMain) { 'esp32s3' } elseif ($EnumerationOnly) { 'esp32s3-usb-enumeration' } elseif ($Ms42Read) { 'esp32s3-ms42-probe' } elseif ($Ms42Monitor) { 'esp32s3-ms42-monitor' } elseif ($Ms42Wifi) { 'esp32s3-ms42-wifi' } elseif ($DigitDemo) { 'esp32s3-digit-demo' } elseif ($OledDemo) { 'esp32s3-oled-demo' } else { 'esp32s3-usb-probe' }
    & $venvPython -m platformio run -e $buildEnvironment
    if ($LASTEXITCODE -ne 0) { throw 'Build failed; nothing has been uploaded.' }
    if ($Upload) {
        # Project-specific flash layout, from the installed Arduino S3 builder
        # and default_16MB.csv. Avoid downloading unused filesystem tools.
        $binaryRoot = Join-Path $env:PLATFORMIO_BUILD_DIR $buildEnvironment
        $esptool = Join-Path $env:PLATFORMIO_CORE_DIR 'packages\tool-esptoolpy\esptool.py'
        $bootApp = Join-Path $env:PLATFORMIO_CORE_DIR 'packages\framework-arduinoespressif32\tools\partitions\boot_app0.bin'
        $bootloader = Join-Path $binaryRoot 'bootloader.bin'
        $partitions = Join-Path $binaryRoot 'partitions.bin'
        $firmware = Join-Path $binaryRoot 'firmware.bin'
        foreach ($requiredFile in @($esptool, $bootApp, $bootloader, $partitions, $firmware)) {
            if (-not (Test-Path -LiteralPath $requiredFile -PathType Leaf)) {
                throw "Missing upload file: $requiredFile"
            }
        }
        & $venvPython $esptool --chip esp32s3 --port $Port --baud 460800 `
            --before default_reset --after hard_reset write_flash -z `
            --flash_mode dio --flash_freq 80m --flash_size 16MB `
            0x0000 $bootloader 0x8000 $partitions 0xe000 $bootApp 0x10000 $firmware
        if ($LASTEXITCODE -ne 0) { throw 'Upload failed; inspect the output before retrying.' }
    }
    Write-Output "Completed: environment=$buildEnvironment upload=$Upload port=$Port"
} finally {
    $env:PLATFORMIO_CORE_DIR = $oldCore
    $env:PLATFORMIO_BUILD_DIR = $oldBuild
    Pop-Location
}
