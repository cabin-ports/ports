# In the container: the check with each compiler.
param([int]$Acp, [string]$MinGW)
$t = 'C:\probe\tools'
Copy-Item "$t\vcruntime140*.dll" (New-Item -ItemType Directory C:\cabin).FullName
Copy-Item C:\probe\cabin.exe C:\cabin
"cabin $env:CABIN_REF"
$path = $env:Path
foreach ($c in "$MinGW\bin\g++.exe", 'cl', 'clang-cl') {
  "== Ninja 1.13, $c"
  if ($c -like '*g++.exe') { $env:Path = "$MinGW\bin;$path"; & $c --version | Select-Object -First 1 }
  if ($c -eq 'cl') { $env:Path = $path; . C:\probe\msvc.ps1; & cl 2>&1 | ForEach-Object { "$_" } | Select-String 'Version' }
  if ($c -eq 'clang-cl') { (Get-Command clang-cl).Source; & $c --version | Select-Object -First 1 }
  powershell -NoProfile -ExecutionPolicy Bypass -File C:\probe\check2.ps1 -Cabin C:\cabin\cabin.exe -Ninja "$t\ninja-1.13\ninja.exe" -Compiler $c -Expect build -Acp $Acp 2>&1 | ForEach-Object { "$_" }
  "exit $LASTEXITCODE"
}
