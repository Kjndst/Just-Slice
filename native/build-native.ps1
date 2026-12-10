param([switch]$Test)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$dist=Join-Path $root '..\dist'
New-Item -ItemType Directory -Force $dist|Out-Null
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(-not $vs){throw 'Microsoft Visual C++ Build Tools with Windows SDK required'}
$vc=Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$libs='d3d11.lib dxgi.lib d2d1.lib dcomp.lib dwmapi.lib dwrite.lib windowscodecs.lib ole32.lib user32.lib shell32.lib advapi32.lib gdi32.lib psapi.lib xaudio2.lib'
Push-Location -LiteralPath $root
try {
 $line='@call "'+$vc+'" >nul && rc /nologo /fo assets.res assets.rc && cl /nologo /O2 /MT /EHsc /utf-8 /std:c++17 /W4 /wd4100 /wd4201 /wd4244 /wd4267 /wd4458 main.cpp assets.res /Fo:main.obj /Fe:"'+(Join-Path $dist 'Just Slice.exe')+'" /link /SUBSYSTEM:WINDOWS '+$libs
 cmd.exe /d /c $line
 if($LASTEXITCODE){throw 'Native compile failed'}
 if($Test){
  $line='@call "'+$vc+'" >nul && cl /nologo /O2 /MT /EHsc /utf-8 /std:c++17 /W4 /wd4100 /wd4201 /wd4244 /wd4267 /wd4458 checks.cpp assets.res /Fo:checks.obj /Fe:"'+(Join-Path $dist 'CheckNative.exe')+'" /link /SUBSYSTEM:CONSOLE '+$libs
  cmd.exe /d /c $line
  if($LASTEXITCODE){throw 'Check compile failed'}
  & (Join-Path $dist 'CheckNative.exe')
  if($LASTEXITCODE){throw 'Native tests failed'}
 }
} finally { Pop-Location }
