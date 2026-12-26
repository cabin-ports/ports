# In a container: which tools start.  ASCII sources only.
Add-Type -Namespace W -Name K -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint GetACP();'
"ACP $([W.K]::GetACP())"
$t = 'C:\probe\tools'
foreach ($n in '1.10', '1.11', '1.13') { "ninja $(& "$t\ninja-$n\ninja.exe" --version)" }
Copy-Item "$t\vcruntime140*.dll" (New-Item -ItemType Directory C:\cabin).FullName
Copy-Item C:\probe\cabin.exe C:\cabin
"cabin: $(& C:\cabin\cabin.exe --version) exit $LASTEXITCODE"
Set-Location (New-Item -ItemType Directory C:\hello).FullName
'#include <vector>
int main() { std::vector<int> v(3); return (int)v.size(); }' | Set-Content -Encoding ascii hello.cc
$path = $env:Path
foreach ($g in 'gcc12', 'gcc16') {
  $env:Path = "$t\$g\mingw64\bin;$path"
  $v = & g++ -dumpfullversion
  & g++ hello.cc -o "$g.exe" 2>&1 | Out-Null
  $built = $LASTEXITCODE
  & ".\$g.exe"
  "$g ${v}: compile $built, run $LASTEXITCODE (3 expected)"
}
$env:Path = $path
. C:\probe\msvc.ps1
foreach ($c in 'cl', 'clang-cl') {
  & $c /nologo /EHsc hello.cc "/Fe$c.exe" 2>&1 | Out-Null
  $built = $LASTEXITCODE
  & ".\$c.exe"
  "${c}: compile $built, run $LASTEXITCODE (3 expected)"
}
exit 0
