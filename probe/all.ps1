# In the container: the detail script with each compiler.
param([int]$Acp)
$t = 'C:\probe\tools'
Copy-Item "$t\vcruntime140*.dll" (New-Item -ItemType Directory C:\cabin).FullName
Copy-Item C:\probe\cabin.exe C:\cabin
. C:\probe\msvc.ps1
foreach ($n in '1.13') {
  foreach ($c in 'cl', 'clang-cl') {
    "== Ninja $n, $c"
    powershell -NoProfile -ExecutionPolicy Bypass -File C:\probe\detail.ps1 -Cabin C:\cabin\cabin.exe -Ninja "$t\ninja-$n\ninja.exe" -Compiler $c -Acp $Acp 2>&1 | ForEach-Object { "$_" }
    "exit $LASTEXITCODE"
  }
}
