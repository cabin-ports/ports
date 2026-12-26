# In the container: the check with every Ninja and compiler.
param([int]$Acp)
$t = 'C:\probe\tools'
Copy-Item "$t\vcruntime140*.dll" (New-Item -ItemType Directory C:\cabin).FullName
Copy-Item C:\probe\cabin.exe C:\cabin
. C:\probe\msvc.ps1
foreach ($n in '1.10', '1.11', '1.13') {
  foreach ($c in 'cl', 'clang-cl') {
    $expect = if ($n -eq '1.10') { 'refuse' } else { 'build' }
    "== Ninja $n, $c"
    powershell -NoProfile -ExecutionPolicy Bypass -File C:\probe\check.ps1 -Cabin C:\cabin\cabin.exe -Ninja "$t\ninja-$n\ninja.exe" -Compiler $c -Expect $expect -Acp $Acp 2>&1 | ForEach-Object { "$_" }
    "exit $LASTEXITCODE"
  }
}
