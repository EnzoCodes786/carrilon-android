# Builds the CARILLON APK with the Android SDK alone: no Gradle, no download.
#   .\build.ps1                release APK for phones (64-bit and 32-bit ARM) and x86-64 devices
#   .\build.ps1 -DebugApk      also accepts test options over adb (see README.md)
#   .\build.ps1 -Abi arm64-v8a only this processor type
param([switch]$DebugApk, [string[]]$Abi = @('arm64-v8a', 'armeabi-v7a', 'x86_64'), [string]$Out = "$PSScriptRoot\build",
      [string]$KeyStore = "$PSScriptRoot\carillon-test.keystore", [string]$KeyPass = 'carillon-test', [string]$KeyAlias = 'carillon')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$sdk = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { "$env:LOCALAPPDATA\Android\Sdk" }
function Find-Newest($path) { Get-ChildItem $path -Directory -ErrorAction SilentlyContinue | Where-Object Name -match '^(android-)?[\d.]+$' | Sort-Object { [version](($_.Name -replace 'android-', '') + $(if ($_.Name -notmatch '\.') { '.0' })) } | Select-Object -Last 1 }
function Invoke-Tool { param([string]$exe, [string[]]$a) & $exe @a; if ($LASTEXITCODE) { throw "$(Split-Path $exe -Leaf) failed" } }
$ndk = Find-Newest "$sdk\ndk"; $bt = Find-Newest "$sdk\build-tools"; $plat = Find-Newest "$sdk\platforms"; $cm = Find-Newest "$sdk\cmake"
foreach ($t in @{ NDK = $ndk; 'build-tools' = $bt; platform = $plat; cmake = $cm }.GetEnumerator()) { if (-not $t.Value) { throw "Android SDK part missing: $($t.Key). Install it in Android Studio > SDK Manager." } }
$bt = $bt.FullName; $androidJar = "$($plat.FullName)\android.jar"; $cmake = "$($cm.FullName)\bin\cmake.exe"; $ninja = "$($cm.FullName)\bin\ninja.exe"
$jbin = if ($env:JAVA_HOME) { "$env:JAVA_HOME\bin\" } else { '' }
$kind = if ($DebugApk) { 'debug' } else { 'release' }
$stage = "$Out\stage-$kind"; if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force "$stage\lib", "$stage\classes" | Out-Null

foreach ($a in $Abi) { # native code
    $b = "$Out\$a"
    Invoke-Tool $cmake @('-S', $root, '-B', $b, '-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$ninja", "-DCMAKE_TOOLCHAIN_FILE=$($ndk.FullName)\build\cmake\android.toolchain.cmake", "-DANDROID_ABI=$a", '-DANDROID_PLATFORM=android-26', '-DANDROID_STL=c++_static', '-DCMAKE_BUILD_TYPE=Release') | Out-Null
    Invoke-Tool $cmake @('--build', $b)
    New-Item -ItemType Directory -Force "$stage\lib\$a" | Out-Null
    Invoke-Tool "$($ndk.FullName)\toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe" @('-o', "$stage\lib\$a\libcarillon.so", "$b\libcarillon.so")
}
# Java, resources, package
Invoke-Tool "${jbin}javac.exe" @('-nowarn', '-source', '11', '-target', '11', '-Xlint:-options', '-classpath', $androidJar, '-d', "$stage\classes", "$root\java\com\aryanqayum\carillon\GameActivity.java")
$cls = Get-ChildItem "$stage\classes" -Recurse -Filter *.class | ForEach-Object FullName
Invoke-Tool "${jbin}java.exe" (@('-cp', "$bt\lib\d8.jar", 'com.android.tools.r8.D8', '--release', '--min-api', '26', '--lib', $androidJar, '--output', $stage) + $cls)
Invoke-Tool "$bt\aapt2.exe" @('compile', '--dir', "$root\res", '-o', "$stage\res.zip")
$link = @('link', '-o', "$stage\base.apk", '-I', $androidJar, '--manifest', "$root\AndroidManifest.xml", "$stage\res.zip")
if ($DebugApk) { $link += '--debug-mode' }
Invoke-Tool "$bt\aapt2.exe" $link
Push-Location $stage
try { # assets go in with jar: on Windows aapt2 writes their names with backslashes, which Android cannot open
    Invoke-Tool "${jbin}jar.exe" @('-u', '-f', 'base.apk', '-M', '-C', $root, 'assets')
    # libraries are stored uncompressed so that Android can map them straight from the APK
    Invoke-Tool "${jbin}jar.exe" @('-u', '-f', 'base.apk', '-0', '-M', 'classes.dex', 'lib')
} finally { Pop-Location }
Invoke-Tool "$bt\zipalign.exe" @('-f', '-P', '16', '4', "$stage\base.apk", "$stage\aligned.apk")
if (-not (Test-Path $KeyStore)) { Invoke-Tool "${jbin}keytool.exe" @('-genkeypair', '-keystore', $KeyStore, '-storepass', $KeyPass, '-keypass', $KeyPass, '-alias', $KeyAlias, '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000', '-dname', 'CN=CARILLON test key') }
$apk = if ($DebugApk) { "$Out\Carillon-debug.apk" } else { New-Item -ItemType Directory -Force "$root\dist" | Out-Null; "$root\dist\Carillon.apk" }
Invoke-Tool "${jbin}java.exe" @('-jar', "$bt\lib\apksigner.jar", 'sign', '--ks', $KeyStore, '--ks-pass', "pass:$KeyPass", '--key-pass', "pass:$KeyPass", '--ks-key-alias', $KeyAlias, '--v4-signing-enabled', 'false', '--out', $apk, "$stage\aligned.apk")
Invoke-Tool "${jbin}java.exe" @('-jar', "$bt\lib\apksigner.jar", 'verify', '--min-sdk-version', '26', $apk)
"{0}  {1:N0} MB" -f $apk, ((Get-Item $apk).Length / 1MB)
