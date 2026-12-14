$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
function Invoke-Checked([string]$exe,[string[]]$flags) {
  & $exe @flags
  if ($LASTEXITCODE) {throw "$exe failed ($LASTEXITCODE)"}
}
New-Item -ItemType Directory -Force dist,dist/package,dist/work/transfer-test | Out-Null
$package='dist/package'
$libs='mfplat','mfreadwrite','mfuuid','ksuser','comctl32','user32','shell32','advapi32','gdiplus','dwmapi','gdi32','ole32','uuid','winhttp' | ForEach-Object {"-l$_"}
$common=@('-std=c++17','-static','-Os','-s','-DUNICODE','-D_UNICODE','-finput-charset=UTF-8','-fexec-charset=UTF-8')
foreach($case in 'test','layout_test','muted_test'){
  Invoke-Checked 'g++.exe' ($common+@("windows/$case.cpp",'-o',"dist/$case.exe"))
  Invoke-Checked "./dist/$case.exe" @()
}
Push-Location windows
try{Invoke-Checked 'windres.exe' @('icon.rc','-O','coff','-o','../dist/icon.o')}finally{Pop-Location}
Invoke-Checked 'g++.exe' ($common+@('-municode','-mwindows','windows/app.cpp','dist/icon.o','-o',"$package/HoldShot.exe")+$libs)
Invoke-Checked 'g++.exe' ($common+@('windows/relay_test.cpp','dist/icon.o','-o','dist/relay_test.exe')+$libs)
Push-Location dist
try{
  [IO.File]::WriteAllBytes("$PWD/work/transfer-test/frame.png",[Convert]::FromBase64String('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII='))
  [IO.File]::WriteAllBytes("$PWD/work/transfer-test/incoming.mp4",[byte[]](1..100))
  Invoke-Checked './relay_test.exe' @()
  $imports=& objdump.exe -p package/HoldShot.exe
  if($LASTEXITCODE -or $imports -match '\b(SendInput|SetWindowsHookExW|mouse_event)\b'){throw 'Unexpected Windows input imports'}
}finally{Pop-Location}
if((Get-Item "$package/HoldShot.exe").VersionInfo.FileVersion -ne (Get-Content VERSION -Raw).Trim()){throw 'Windows version mismatch'}
$items='LICENSE','RELAY-LICENSE.txt','Practice.html','README.md','README.en.md'
Copy-Item -LiteralPath $items -Destination $package
$paths=@("$package/HoldShot.exe")+@($items|ForEach-Object {"$package/$_"})
Compress-Archive -LiteralPath $paths -DestinationPath 'dist/HoldShot-Windows11-x64.zip' -Force
