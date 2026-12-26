# On the runner: fetch the tools, and make a container image with the code page.
param([string]$Tag, [int]$Acp)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory C:\probe\tools, C:\probe\fetch | Out-Null
function Fetch($name, $sha, $url) {
  $file = "C:\probe\fetch\$name.zip"
  curl.exe -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o $file $url
  if ($LASTEXITCODE) { throw "could not fetch $name" }
  if ((Get-FileHash $file -Algorithm SHA256).Hash -ne $sha) { throw "wrong digest of $name" }
  7z x -y "-oC:\probe\tools\$name" $file | Out-Null
  if ($LASTEXITCODE) { throw "could not unpack $name" }
}
$ninja = 'https://github.com/ninja-build/ninja/releases/download'
Fetch ninja-1.10 bbde850d247d2737c5764c927d1071cbb1f1957dcabda4a130fa8547c12c695f "$ninja/v1.10.2/ninja-win.zip"
Fetch ninja-1.11 524b344a1a9a55005eaf868d991e090ab8ce07fa109f1820d40e74642e289abc "$ninja/v1.11.1/ninja-win.zip"
Fetch ninja-1.13 07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65 "$ninja/v1.13.2/ninja-win.zip"

# What vcvars64 sets, for a container that has neither the registry keys nor vswhere.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$set = cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set"
if ($LASTEXITCODE) { throw 'vcvars64 failed' }
$lines = foreach ($line in $set) {
  $name, $value = $line -split '=', 2
  if ($name -eq 'Path') {
    $old = $env:Path -split ';'
    $added = ($value -split ';' | Where-Object { $_ -and $old -notcontains $_ }) -join ';'
    "`$env:Path = '$added;C:\Program Files\LLVM\bin;' + `$env:Path"
  } elseif ($name -and [Environment]::GetEnvironmentVariable($name) -ne $value -and $name -ne 'PROMPT') {
    "`$env:$name = '$($value -replace "'", "''")'"
  }
}
$lines | Set-Content C:\probe\msvc.ps1
Copy-Item "$env:SystemRoot\System32\vcruntime140*.dll" C:\probe\tools
Copy-Item "$PSScriptRoot\*.ps1" C:\probe

$image = "mcr.microsoft.com/windows/servercore:$Tag"
docker pull --quiet $image
if ($LASTEXITCODE) { throw 'could not pull the image' }
# 1252 is what the image has.
$locale = @{ 932 = 'ja-JP'; 936 = 'zh-CN'; 949 = 'ko-KR'; 950 = 'zh-TW'; 1252 = 'en-US' }[$Acp]
docker run --isolation=process --name setup $image powershell -NoProfile -Command "Set-WinSystemLocale $locale"
docker commit setup probe | Out-Null
if ($LASTEXITCODE) { throw 'could not make the image' }
"VS=$vs" >> $env:GITHUB_ENV
exit 0
