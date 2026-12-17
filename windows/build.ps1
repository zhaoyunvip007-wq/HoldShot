$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
function Invoke-Checked([string]$exe,[string[]]$flags) {
  & $exe @flags
  if ($LASTEXITCODE) {throw "$exe failed ($LASTEXITCODE)"}
}
New-Item -ItemType Directory -Force dist,dist/package,dist/work/transfer-test | Out-Null
$package='dist/package'
$bash = 'bash.exe'
if ($env:GITHUB_ACTIONS -eq 'true') {
  $bash = 'C:\Program Files\Git\bin\bash.exe'
  $name = 'llvm-mingw-20261202-ucrt-x86_64'
  $archive = "$env:RUNNER_TEMP/$name.zip"
  Invoke-Checked 'curl.exe' @('-fsSL','--retry','3',"https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/$name.zip",'-o',$archive)
  if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne '89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158') {throw 'LLVM-MinGW archive checksum mismatch'}
  Invoke-Checked '7z.exe' @('x','-y',"-o$env:RUNNER_TEMP",$archive)
  $env:PATH="$env:RUNNER_TEMP\$name\bin;$env:PATH"
}
Invoke-Checked $bash @('wire/deps.sh','win')
$libs='mbedtls','mbedx509','mbedcrypto','ws2_32','bcrypt','dnsapi','runtimeobject','mfplat' ,'mfreadwrite','mfuuid','ksuser','comctl32','user32','shell32','advapi32','gdiplus','dwmapi','gdi32','ole32','uuid','winhttp' | ForEach-Object {"-l$_"}
$common=@('-std=c++17','-static','-O2','-Idist/tls-win/include','-Idist/lz4-1.10.0/lib','-Ldist/tls-win/library','-s','-DUNICODE','-D_UNICODE','-finput-charset=UTF-8','-fexec-charset=UTF-8')
if ($env:GITHUB_REF_NAME -match '^v[0-9]+\.[0-9]+\.[0-9]+-rc\.([0-9]+)$') {
  $common+=('-DHOLDSHOT_RC='+$Matches[1])
}
foreach($case in 'test','layout_test','muted_test'){
  Invoke-Checked 'g++.exe' ($common+@("windows/$case.cpp",'-o',"dist/$case.exe"))
  Invoke-Checked "./dist/$case.exe" @()
}
Push-Location windows
try{Invoke-Checked 'windres.exe' @('icon.rc','-O','coff','-o','../dist/icon.o')}finally{Pop-Location}
Invoke-Checked 'g++.exe' ($common+@('-municode','-mwindows','windows/app.cpp','dist/icon.o','wire/wire.cpp','dist/tls-win/lz4.o','-o',"$package/HoldShot.exe")+$libs)
Invoke-Checked 'g++.exe' ($common+@('windows/relay_test.cpp','dist/icon.o','wire/wire.cpp','dist/tls-win/lz4.o','-o','dist/relay_test.exe')+$libs)
Invoke-Checked 'g++.exe' ($common+@('-DHS_TEST','wire/test.cpp','dist/tls-win/lz4.o','-o','dist/wire_test.exe')+$libs)
Push-Location dist
try{
  [IO.File]::WriteAllBytes("$PWD/work/transfer-test/frame.png",[Convert]::FromBase64String('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII='))
  [IO.File]::WriteAllBytes("$PWD/work/transfer-test/incoming.mp4",[byte[]](1..100))
  Invoke-Checked './wire_test.exe' @()
  Invoke-Checked './relay_test.exe' @()
  if ($env:GITHUB_ACTIONS -eq 'true') {
    Invoke-Checked './relay_test.exe' @('--test-panel')
    Invoke-Checked 'npm.cmd' @('install','--prefix','.','--ignore-scripts','--no-audit','--no-fund','--no-save','playwright-core@1.55.1')
    Copy-Item ../windows/paste_test.cjs .
    Invoke-Checked 'node.exe' @('paste_test.cjs')
  }
  $imports=& objdump.exe -p package/HoldShot.exe
  if($LASTEXITCODE -or $imports -match '\b(SendInput|SetWindowsHookExW|mouse_event)\b'){throw 'Unexpected Windows input imports'}
}finally{Pop-Location}
if((Get-Item "$package/HoldShot.exe").VersionInfo.FileVersion -ne (Get-Content VERSION -Raw).Trim()){throw 'Windows version mismatch'}
$items='WIRE-LICENSES.txt','LICENSE','RELAY-LICENSE.txt','Practice.html','README.md','README.en.md','BUILD.md'
Copy-Item -LiteralPath $items -Destination $package
$paths=@("$package/HoldShot.exe")+@($items|ForEach-Object {"$package/$_"})
New-Item -ItemType Directory -Force "$package/docs" | Out-Null
Copy-Item -Path 'docs/*.png' -Destination "$package/docs"
$paths+="$package/docs"
Compress-Archive -LiteralPath $paths -DestinationPath 'dist/HoldShot-Windows11-x64.zip' -Force
