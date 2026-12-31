param([Parameter(Mandatory)][string]$Lab,[switch]$Package)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$labPath=(Resolve-Path $Lab).Path
Set-Location $labPath
$jdk=(Get-ChildItem -Directory 'jdk-17*' | Select-Object -First 1).FullName
$env:JAVA_HOME=$jdk
$env:Path="$jdk\bin;"+$env:Path
$tools=(Resolve-Path android-15).Path
$platform=(Resolve-Path android-35/android.jar).Path
$sdl=(Resolve-Path SDL2-2.32.10).Path
if (!$Package) {
    foreach ($folder in 'java','compiled','generated','stage','stage/lib/arm64-v8a','assets','res/drawable'){
        New-Item -ItemType Directory -Force $folder | Out-Null
    }
    Copy-Item "$sdl/android-project/app/src/main/java/org" java -Recurse -Force
    # The port uses larger stack frames than the default Android Java thread.
    $activity=(Resolve-Path java/org/libsdl/app/SDLActivity.java).Path
    $code=[IO.File]::ReadAllText($activity).Replace('new Thread(new SDLMain(), "SDLThread")','new Thread(null, new SDLMain(), "SDLThread", 16777216L)')
    [IO.File]::WriteAllText($activity,$code,[Text.UTF8Encoding]::new($false))
    Copy-Item "$PSScriptRoot/res/*" res -Recurse -Force
    Copy-Item "$PSScriptRoot/icon.png" res/drawable/icon.png -Force
    Copy-Item "$root/LICENSE","$root/THIRD-PARTY-NOTICES.md" assets -Force
    Copy-Item "$sdl/LICENSE.txt" assets/SDL2.txt -Force
    & "$tools/aapt2.exe" compile --dir res -o compiled.zip
    if($LASTEXITCODE){throw 'aapt compile'}
    & "$tools/aapt2.exe" link -I $platform -o base.apk --manifest "$PSScriptRoot/AndroidManifest.xml" --java generated -A assets compiled.zip
    if($LASTEXITCODE){throw 'aapt link'}
    $files=Get-ChildItem java,generated -Recurse -Filter *.java | ForEach-Object {$_.FullName}
    & javac.exe -encoding UTF-8 -source 8 -target 8 -bootclasspath "$platform;$tools/core-lambda-stubs.jar" -d compiled @files "$PSScriptRoot/Setup.java" "$PSScriptRoot/LanLogs.java" "$PSScriptRoot/WarlockImport.java" "$PSScriptRoot/GameplayRecorder.java"
    if($LASTEXITCODE){throw 'javac'}
    & jar.exe cf classes.jar -C compiled .
    if($LASTEXITCODE){throw 'jar'}
    & java.exe -cp "$tools/lib/d8.jar" com.android.tools.r8.D8 --min-api 26 --lib $platform --output stage classes.jar
    if($LASTEXITCODE){throw 'D8'}
    return
}
# Private local debug key only. Never include the keystore with an APK.
if(!(Test-Path test.keystore)){
    & keytool.exe -genkeypair -alias androiddebugkey -keystore test.keystore -storepass android -keypass android -dname "CN=Sanctuary Unbound Local Test" -keyalg RSA -keysize 3072 -validity 3650
    if($LASTEXITCODE){throw 'keytool'}
}
# Incremental ndk-build can reuse net.o when only the version macro changes.
$manifest=[xml](Get-Content "$PSScriptRoot/AndroidManifest.xml" -Raw)
$version=$manifest.manifest.GetAttribute("versionName","http://schemas.android.com/apk/res/android")
$native=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Resolve-Path libs/arm64-v8a/libmain.so).Path))
if(!$version -or !$native.Contains("D2PN12 v$version" + [char]0)){throw "LAN version mismatch. Rebuild Android native objects before packaging."}
Copy-Item libs/arm64-v8a/libSDL2.so,libs/arm64-v8a/libmain.so stage/lib/arm64-v8a -Force
Copy-Item base.apk unsigned.apk -Force
& jar.exe uf unsigned.apk -C stage classes.dex -C stage lib
if($LASTEXITCODE){throw 'jar'}
& "$tools/zipalign.exe" -f -P 16 4 unsigned.apk aligned.apk
if($LASTEXITCODE){throw 'align'}
# Setup checks this exact filename against the installed Android version code.
$manifest=[xml](Get-Content "$PSScriptRoot/AndroidManifest.xml" -Raw)
$code=[int]$manifest.manifest.GetAttribute("versionCode","http://schemas.android.com/apk/res/android")
if($code -lt 1){throw 'Missing Android version code'}
$out="Sanctuary-Unbound-Android-ARM64-experimental-$code.apk"
& java.exe -jar "$tools/lib/apksigner.jar" sign --ks test.keystore --ks-pass pass:android --out $out aligned.apk
if($LASTEXITCODE){throw 'sign'}
& java.exe -jar "$tools/lib/apksigner.jar" verify --verbose $out
if($LASTEXITCODE){throw 'verify'}
& "$tools/zipalign.exe" -c -P 16 4 $out
if($LASTEXITCODE){throw 'verify alignment'}
Get-Item $out | Select-Object Name,Length
