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

# The newest NDK and CMake of the SDK.
$Ndk = $env:ANDROID_NDK_HOME
if (-not $Ndk) {
    $Ndk = Get-ChildItem (Join-Path $Sdk "ndk") -Directory -ErrorAction SilentlyContinue |
        Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty FullName
}
$Toolchain = if ($Ndk) { Join-Path $Ndk "build\cmake\android.toolchain.cmake" } else { "" }
if (-not $Toolchain -or -not (Test-Path $Toolchain)) { throw "No Android NDK found under $Sdk\ndk" }
$CMakeDir = Get-ChildItem (Join-Path $Sdk "cmake") -Directory -ErrorAction SilentlyContinue |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
if (-not $CMakeDir) { throw "No CMake found under $Sdk\cmake" }
$CMake = Join-Path $CMakeDir.FullName "bin\cmake.exe"
$Ninja = Join-Path $CMakeDir.FullName "bin\ninja.exe"

$BuildDir = Join-Path $AndroidDir "build"
# Kept between builds, because only few changes touch the native code.
$NativeDir = Join-Path $AndroidDir ".native"
$WebDir = Join-Path $RepoRoot "web"
$Abis = "arm64-v8a", "armeabi-v7a", "x86_64"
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

Write-Host "0/5 Building the native library..."
foreach ($Abi in $Abis) {
    $AbiDir = Join-Path $NativeDir $Abi
    & $CMake -S (Join-Path $AndroidDir "native") -B $AbiDir -G Ninja "-DCMAKE_MAKE_PROGRAM=$Ninja" `
        "-DCMAKE_TOOLCHAIN_FILE=$Toolchain" "-DANDROID_ABI=$Abi" "-DANDROID_PLATFORM=android-26" `
        "-DCMAKE_BUILD_TYPE=Release" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "cmake failed for $Abi" }
    & $CMake --build $AbiDir
    if ($LASTEXITCODE -ne 0) { throw "native build failed for $Abi" }
}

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

# Inject classes.dex, the native library and the viewer page into the APK using .NET ZipFile
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::Open($UnsignedApk, [System.IO.Compression.ZipArchiveMode]::Update)
try {
    $entry = $zip.GetEntry("classes.dex")
    if ($entry) { $entry.Delete() }
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $DexDir "classes.dex"), "classes.dex", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    foreach ($Abi in $Abis) {
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $NativeDir "$Abi\libtailremote.so"), "lib/$Abi/libtailremote.so", [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
    # "Share this screen" hands the viewer page to the device that watches. aapt2 on Windows would write
    # the folders with backslashes, and Android would not find the files.
    foreach ($File in Get-ChildItem $WebDir -Recurse -File) {
        $Name = "assets/viewer/" + $File.FullName.Substring($WebDir.Length + 1).Replace("\", "/")
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $File.FullName, $Name, [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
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
