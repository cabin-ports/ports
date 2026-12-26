# On the runner: fetch the tools, and make one container image per code page.
param([string]$Tag)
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
$mingw = 'https://github.com/niXman/mingw-builds-binaries/releases/download'
Fetch ninja-1.10 bbde850d247d2737c5764c927d1071cbb1f1957dcabda4a130fa8547c12c695f "$ninja/v1.10.2/ninja-win.zip"
Fetch ninja-1.11 524b344a1a9a55005eaf868d991e090ab8ce07fa109f1820d40e74642e289abc "$ninja/v1.11.1/ninja-win.zip"
Fetch ninja-1.13 07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65 "$ninja/v1.13.2/ninja-win.zip"
Fetch gcc12 dc1f299e8450c96f59f4b8f7c1290ebb78ee00ddb71f9ed4ca0efaf5462f8c4e "$mingw/12.2.0-rt_v10-rev2/x86_64-12.2.0-release-posix-seh-ucrt-rt_v10-rev2.7z"
Fetch gcc16 26788998d615856a915e1eeacb0854fce87bc608fa9a0c16f96bcbfdcf3415c0 "$mingw/16.2.0-rt_v14-rev1/x86_64-16.2.0-release-posix-seh-ucrt-rt_v14-rev1.7z"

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
foreach ($l in @('ja-JP', 932), @('zh-CN', 936), @('ko-KR', 949), @('zh-TW', 950)) {
  docker run --isolation=process --name "a$($l[1])" $image powershell -NoProfile -Command "Set-WinSystemLocale $($l[0])"
  docker commit "a$($l[1])" "a$($l[1])" | Out-Null
  if ($LASTEXITCODE) { throw "could not make the image for $($l[1])" }
}
"VS=$vs" >> $env:GITHUB_ENV
exit 0
