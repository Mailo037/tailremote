param(
    [string]$VersionName = "",
    [int]$VersionCode = 1,
    [string]$KeystorePath = $env:ANDROID_KEYSTORE_PATH,
    [string]$KeystorePass = $env:ANDROID_KEYSTORE_PASS,
    [string]$KeyAlias = $env:ANDROID_KEY_ALIAS,
    [string]$KeyPass = $env:ANDROID_KEY_PASS
)

$ErrorActionPreference = "Stop"

$AndroidDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot = Split-Path -Parent $AndroidDir
# aapt2 only applies --version-name/--version-code when the manifest does not set them itself.
if (-not $VersionName) {
    $CMakeText = Get-Content (Join-Path $RepoRoot "windows\CMakeLists.txt") -Raw
    if ($CMakeText -notmatch 'set\(TAILREMOTE_VERSION "([0-9.]+)"') { throw "TAILREMOTE_VERSION not found" }
    $VersionName = $Matches[1]
}
$Sdk = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } elseif ($env:ANDROID_SDK_ROOT) { $env:ANDROID_SDK_ROOT } else { Join-Path $env:LOCALAPPDATA "Android\Sdk" }

if (-not (Test-Path $Sdk)) {
    throw "Android SDK not found. Set ANDROID_HOME."
}

$BuildToolsDir = Get-ChildItem (Join-Path $Sdk "build-tools") -Directory | Sort-Object Name -Descending | Select-Object -First 1
if (-not $BuildToolsDir) { throw "No Android build-tools found under $Sdk\build-tools" }
$BuildTools = $BuildToolsDir.FullName

$PlatformDir = Get-ChildItem (Join-Path $Sdk "platforms") -Directory | Where-Object { $_.Name -match '^android-\d+$' } | Sort-Object { [int]($_.Name -replace 'android-','') } -Descending | Select-Object -First 1
if (-not $PlatformDir) { throw "No Android platform jar found under $Sdk\platforms" }
$AndroidJar = Join-Path $PlatformDir.FullName "android.jar"

$Jbr = "C:\Program Files\Android\Android Studio\jbr"
$JavaHome = if (Test-Path (Join-Path $Jbr "bin\javac.exe")) { $Jbr } elseif ($env:JAVA_HOME -and (Test-Path (Join-Path $env:JAVA_HOME "bin\javac.exe"))) { $env:JAVA_HOME } else { "" }
$Javac = if ($JavaHome) { Join-Path $JavaHome "bin\javac.exe" } else { "javac" }
$Keytool = if ($JavaHome) { Join-Path $JavaHome "bin\keytool.exe" } else { "keytool" }
if ($JavaHome) { $env:JAVA_HOME = $JavaHome }

$Aapt2 = Join-Path $BuildTools "aapt2.exe"
$D8 = Join-Path $BuildTools "d8.bat"
$Zipalign = Join-Path $BuildTools "zipalign.exe"
$Apksigner = Join-Path $BuildTools "apksigner.bat"

$BuildDir = Join-Path $AndroidDir "build"
$DistDir = Join-Path $AndroidDir "dist"
$ResFlat = Join-Path $BuildDir "res.zip"
$GenDir = Join-Path $BuildDir "gen"
$ClassesDir = Join-Path $BuildDir "classes"
$DexDir = Join-Path $BuildDir "dex"
$UnsignedApk = Join-Path $BuildDir "unsigned.apk"
$AlignedApk = Join-Path $BuildDir "aligned.apk"
$FinalApk = Join-Path $DistDir "TailRemote-android.apk"

if (Test-Path $BuildDir) { Remove-Item $BuildDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $GenDir, $ClassesDir, $DexDir, $DistDir | Out-Null

# Keep launcher brand icon in sync with web/icon.svg
Copy-Item (Join-Path $RepoRoot "web\icon.svg") (Join-Path $AndroidDir "assets\icon.svg") -Force

Write-Host "1/5 Compiling resources with aapt2..."
& $Aapt2 compile --dir (Join-Path $AndroidDir "res") -o $ResFlat
if ($LASTEXITCODE -ne 0) { throw "aapt2 compile failed" }

Write-Host "2/5 Linking APK skeleton..."
& $Aapt2 link `
    -o $UnsignedApk `
    -I $AndroidJar `
    --manifest (Join-Path $AndroidDir "AndroidManifest.xml") `
    -A (Join-Path $AndroidDir "assets") `
    --java $GenDir `
    --version-name $VersionName `
    --version-code $VersionCode `
    --auto-add-overlay `
    $ResFlat
if ($LASTEXITCODE -ne 0) { throw "aapt2 link failed" }

Write-Host "3/5 Compiling Java sources..."
$JavaFiles = @(Get-ChildItem (Join-Path $AndroidDir "src") -Recurse -Filter "*.java" | ForEach-Object { $_.FullName }) +
             @(Get-ChildItem $GenDir -Recurse -Filter "*.java" | ForEach-Object { $_.FullName })
& $Javac --release 11 -classpath $AndroidJar -d $ClassesDir @JavaFiles
if ($LASTEXITCODE -ne 0) { throw "javac failed" }

Write-Host "4/5 Building DEX and packaging APK..."
$ClassFiles = @(Get-ChildItem $ClassesDir -Recurse -Filter "*.class" | ForEach-Object { $_.FullName })
& $D8 --min-api 26 --lib $AndroidJar --output $DexDir @ClassFiles
if ($LASTEXITCODE -ne 0) { throw "d8 failed" }

# Inject classes.dex into APK zip using .NET ZipFile
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::Open($UnsignedApk, [System.IO.Compression.ZipArchiveMode]::Update)
try {
    $entry = $zip.GetEntry("classes.dex")
    if ($entry) { $entry.Delete() }
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $DexDir "classes.dex"), "classes.dex", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
} finally {
    $zip.Dispose()
}

& $Zipalign -f -p 4 $UnsignedApk $AlignedApk
if ($LASTEXITCODE -ne 0) { throw "zipalign failed" }

Write-Host "5/5 Signing APK..."
if (-not $KeystorePath) {
    $KsDir = Join-Path $AndroidDir ".keystore"
    New-Item -ItemType Directory -Force -Path $KsDir | Out-Null
    $KeystorePath = Join-Path $KsDir "local.jks"
    $KeystorePass = "tailremote-local"
    $KeyAlias = "tailremote"
    $KeyPass = "tailremote-local"
    if (-not (Test-Path $KeystorePath)) {
        & $Keytool -genkeypair -v -keystore $KeystorePath -storepass $KeystorePass -alias $KeyAlias -keypass $KeyPass -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=TailRemote,O=TailRemote,C=US"
        if ($LASTEXITCODE -ne 0) { throw "keytool failed" }
    }
}

& $Apksigner sign --ks $KeystorePath --ks-pass "pass:$KeystorePass" --ks-key-alias $KeyAlias --key-pass "pass:$KeyPass" --out $FinalApk $AlignedApk
if ($LASTEXITCODE -ne 0) { throw "apksigner sign failed" }

& $Apksigner verify --verbose $FinalApk
if ($LASTEXITCODE -ne 0) { throw "apksigner verify failed" }

$Badging = (& $Aapt2 dump badging $FinalApk) -join "`n"
if (-not $Badging.Contains("versionCode='$VersionCode' versionName='$VersionName'")) {
    throw "APK does not report version $VersionName ($VersionCode)"
}

$sizeKb = [Math]::Round((Get-Item $FinalApk).Length / 1KB, 1)
Write-Host "OK: Built $FinalApk ($sizeKb KB)"
