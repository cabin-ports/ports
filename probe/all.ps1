# In the container: the second detail script with g++ and clang-cl.
param([int]$Acp, [string]$MinGW)
$t = 'C:\probe\tools'
Copy-Item "$t\vcruntime140*.dll" (New-Item -ItemType Directory C:\cabin).FullName
Copy-Item C:\probe\cabin.exe C:\cabin
"cabin $env:CABIN_REF"
$path = $env:Path
foreach ($c in "$MinGW\bin\g++.exe", 'clang-cl') {
  "== Ninja 1.13, $c"
  if ($c -like '*g++.exe') { $env:Path = "$MinGW\bin;$path"; & $c --version | Select-Object -First 1 }
  if ($c -eq 'clang-cl') { $env:Path = $path; . C:\probe\msvc.ps1; (Get-Command link).Source; (Get-Command clang-cl).Source; & $c --version | Select-Object -First 1 }
  powershell -NoProfile -ExecutionPolicy Bypass -File C:\probe\detail2.ps1 -Cabin C:\cabin\cabin.exe -Ninja "$t\ninja-1.13\ninja.exe" -Compiler $c -Expect build -Acp $Acp 2>&1 | ForEach-Object { "$_" }
  "exit $LASTEXITCODE"
}
