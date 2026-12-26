# Checks that Cabin builds projects with non-ASCII paths and defines under this
# machine's code page, or refuses to with a Ninja that does not read UTF-8.
#
# -Compiler: cl or clang-cl, by name or path, with its environment set.
# -Expect:   build, or refuse for a Ninja that does not read UTF-8.
# -Acp:      the code page that this machine must have.
param(
    [Parameter(Mandatory = $true)][string]$Cabin,
    [Parameter(Mandatory = $true)][string]$Ninja,
    [Parameter(Mandatory = $true)][string]$Compiler,
    [Parameter(Mandatory = $true)][ValidateSet('refuse', 'build')][string]$Expect,
    [Parameter(Mandatory = $true)][int]$Acp
)
$ErrorActionPreference = 'Continue'
$script:failed = 0
$script:number = 0

function Step([string[]]$want, [string]$got) {
    $script:number++
    $result = 'ok'
    if ($want -cnotcontains $got) { $result = 'FAIL'; $script:failed++ }
    if ($want -ccontains 'refused') { $result += $(if ($got -eq 'refused') { ', refused' } else { ', not refused' }) }
    Write-Host "step $($script:number): $result"
}

# The exit code and the text of a command; -1 if it does not start.
function Run([string]$exe, [string[]]$arguments) {
    $global:LASTEXITCODE = -1
    try { $text = & $exe @arguments 2>&1 | ForEach-Object { "$_" } } catch { $text = @() }
    return @{ Code = $global:LASTEXITCODE; Text = (($text -join ' ') -replace '[^\x21-\x7E]+', ' ') }
}

function Save([string]$path, [string]$text) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $false))
}

function New-Dir { return Join-Path $script:base ([Guid]::NewGuid().ToString('N').Substring(0, 8)) }

# The outcome of `cabin build` in $dir: built, refused or failed.
function Build([string]$dir) {
    Set-Location -LiteralPath $dir
    $run = Run $Cabin (@('build') + $script:select)
    Set-Location -LiteralPath $script:base
    if ($run.Code -eq 0) { return 'built' }
    if ($run.Text -match 'non-ASCII text') { return 'refused' }
    return 'failed'
}

function Find([string]$dir, [string[]]$names) {
    return Get-ChildItem -LiteralPath (Join-Path $dir 'build') -Recurse -File -Force |
        Where-Object { $names -contains $_.Name } | Select-Object -First 1
}

# What the program that was built in $dir returns; -1 if it does not start.
function Start-App([string]$dir) {
    $app = Find $dir @('app.exe', 'app')
    if (-not $app) { return -1 }
    return (Run $app.FullName @()).Code
}

function Get-Manifest([string]$targets) {
    return "[package]`nname = `"probe`"`nversion = `"0.1.0`"`nc-standard = `"c11`"`ncxx-standard = `"c++17`"`n$targets"
}

# A program with one define for each character. It returns 0 if the compiler
# got every one as the manifest has it.
function Test-Defines([string[]]$want, [int[]]$codes, [int]$padding, [bool]$assembly) {
    $dir = New-Dir
    $defines = New-Object Text.StringBuilder
    $checks = New-Object Text.StringBuilder
    foreach ($code in $codes) {
        $name = 'C_{0:X4}' -f $code
        $text = 'a ' + [char]$code
        $bytes = -join ([Text.Encoding]::UTF8.GetBytes($text) | ForEach-Object { '\x{0:x2}' -f $_ })
        [void]$defines.Append("  '$name=`"$text`"',`n")
        [void]$checks.Append("  if (std::strcmp($name, `"$bytes`") != 0) return 1;`n")
    }
    for ($i = 0; $i -lt $padding; $i++) {
        [void]$defines.Append("  'PADDING_THAT_MAKES_THE_COMMAND_LINE_LONG_ENOUGH_FOR_A_RESPONSE_FILE_$i=$i',`n")
    }
    $sources = '"main.cc"'
    if ($assembly) {
        $sources += ', "value.asm"'
        Save (Join-Path $dir 'value.asm') ".code`nPUBLIC asm_result`nasm_result PROC`n  mov eax, ASM_VALUE`n  ret`nasm_result ENDP`nEND`n"
    } else {
        Save (Join-Path $dir 'value.h') "extern `"C`" int asm_result() { return ASM_VALUE; }`n"
    }
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest @"
[target.app]
type = "executable"
sources = [$sources]
defines = [
  'ASM_VALUE=0',
$defines]
"@)
    $value = if ($assembly) { 'extern "C" int asm_result();' } else { '#include "value.h"' }
    Save (Join-Path $dir 'main.cc') "#include <cstring>`n$value`nint main() {`n$checks  return asm_result();`n}`n"
    $got = Build $dir
    if ($got -eq 'built') {
        $got = switch (Start-App $dir) { 0 { 'same text' } 1 { 'other text' } default { 'no start' } }
    }
    Step $want $got
}

# A library with one source for each character, named with it, and a program.
function Test-Names([string[]]$want, [int[]]$codes) {
    $dir = New-Dir
    $sources = @(); $declarations = ''; $sum = '0'
    foreach ($code in $codes) {
        $name = 'n{0:X4}' -f $code
        $file = "$name$([char]$code).cc"
        Save (Join-Path $dir $file) "int $name() { return 0; }`n"
        $sources += "`"$file`""
        $declarations += "int $name();`n"
        $sum += " + $name()"
    }
    Save (Join-Path $dir 'main.cc') "${declarations}int main() { return $sum; }`n"
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest @"
[target.names]
type = "library"
sources = [$($sources -join ', ')]
[target.app]
type = "executable"
sources = ["main.cc"]
deps = ["names"]
"@)
    $got = Build $dir
    if ($got -eq 'built' -and (Start-App $dir) -ne 0) { $got = 'wrong program' }
    Step $want $got
}

# A project whose directory, header directory and one source are named $name:
# an unchanged build does no work, and a changed header rebuilds what uses it.
function Test-Paths([string[]]$want, [string]$name) {
    $dir = "$(New-Dir)-$name"
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest @"
[target.app]
type = "executable"
sources = ["src/main.cc", "src/inner.c", "src/plain.cc", "src/s$name.cc"]
include-dirs = ["include"]
"@)
    $header = Join-Path $dir "include/h$name/value.h"
    Save $header "#define VALUE 0`n"
    Save (Join-Path $dir 'src/main.cc') @"
#include "h$name/value.h"
extern "C" int inner(void);
int plain();
int named();
int main() { return VALUE == inner() ? VALUE + plain() + named() : 9; }
"@
    Save (Join-Path $dir 'src/inner.c') "#include `"h$name/value.h`"`nint inner(void) { return VALUE; }`n"
    Save (Join-Path $dir 'src/plain.cc') "int plain() { return 0; }`n"
    Save (Join-Path $dir "src/s$name.cc") "int named() { return 0; }`n"

    $got = Build $dir
    if ($got -eq 'built') {
        $same = Plan $dir
        $works = (Start-App $dir) -eq 0
        Save $header "#define VALUE 3`n"
        $changed = Plan $dir
        $works = $works -and $same -match 'no work to do' -and $changed -match 'main\.cc\.o' -and
            $changed -match 'inner\.c\.o' -and $changed -notmatch 'plain\.cc\.o'
        $got = Build $dir
        if ($got -eq 'built' -and -not ($works -and (Start-App $dir) -eq 3)) { $got = 'wrong rebuild' }
    }
    Step $want $got
}

# What Ninja would do now.
function Plan([string]$dir) {
    Set-Location -LiteralPath (Find $dir @('build.ninja')).DirectoryName
    $run = Run $Ninja @('-n')
    Set-Location -LiteralPath $script:base
    return $run.Text
}

$codePage = [Text.Encoding]::Default.CodePage
$kind = [IO.Path]::GetFileNameWithoutExtension($Compiler)
Write-Host "code page $codePage, compiler $kind, expect $Expect"
Step @("$Acp") "$codePage"
if ($script:failed) { exit 1 }

$env:NINJA = $Ninja
$env:CABIN_NO_CONFIG = '1'
$env:CABIN_NET_OFFLINE = '1'
$folder = Split-Path -Parent $Compiler
if ($folder) { $env:PATH = $folder + [IO.Path]::PathSeparator + $env:PATH }
$select = @('--cc', $Compiler, '--cxx', $Compiler)
$base = Join-Path ([IO.Path]::GetTempPath()) ('cabin-check-' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
[void][IO.Directory]::CreateDirectory($base)

$ranges = @(
    (0xA1..0xAC + 0xAE..0xFF),
    (0x2010..0x2027 + 0x2030..0x205E + 0x20A0..0x20B0),
    (0x3000..0x3020 + 0x3041..0x3096 + 0x30A1..0x30FA),
    (0x4E00..0x4E3F + 0x8860..0x8880),
    (0xAC00..0xAC3F + 0xD440..0xD460),
    (0xFF01..0xFF9F),
    (0x0391..0x03A1 + 0x0410..0x044F + 0x0840..0x0858 + 0x0860..0x086A)
)
$plain = 0x30..0x39 + 0x41..0x5A

# ASCII builds with every Ninja.
Test-Defines @('same text') $plain 0 $false
Test-Defines @('same text') $plain 400 $false
Test-Names @('built') $plain
Test-Paths @('built') 'plain'
if ($kind -eq 'cl') { Test-Defines @('same text') $plain 0 $true }

if ($Expect -eq 'refuse') {
    foreach ($range in $ranges) { Test-Defines @('refused') $range 0 $false }
    Test-Names @('refused') $ranges[2]
    Test-Paths @('refused') (-join [char[]](0x65E5, 0x672C, 0x8A9E))
} else {
    foreach ($range in $ranges) {
        Test-Defines @('same text') $range 0 $false
        Test-Names @('built') $range
        if ($kind -eq 'cl') { Test-Defines @('same text') $range 0 $true }
    }
    Test-Defines @('same text') ($ranges[2] + $ranges[3] + $ranges[5]) 400 $false
    Test-Paths @('built') (-join [char[]](0x2713, 0xE9, 0x65E5, 0x672C, 0x8A9E, 0x308B, 0x8868, 0xD45C))
}

Set-Location -LiteralPath ([IO.Path]::GetTempPath())
Remove-Item -LiteralPath $base -Recurse -Force
Write-Host "$($script:number) steps, $($script:failed) not as expected"
exit [int]($script:failed -gt 0)
