# Finds which characters and which command lengths a build with non-ASCII names
# or directories does not take. Takes the parameters of check.ps1.
param(
    [Parameter(Mandatory = $true)][string]$Cabin,
    [Parameter(Mandatory = $true)][string]$Ninja,
    [Parameter(Mandatory = $true)][string]$Compiler,
    [string]$Expect = 'build',
    [int]$Acp = 0
)
$ErrorActionPreference = 'Continue'
$env:NINJA = $Ninja
$env:CABIN_NO_CONFIG = '1'
$env:CABIN_NET_OFFLINE = '1'
$folder = Split-Path -Parent $Compiler
if ($folder) { $env:PATH = $folder + [IO.Path]::PathSeparator + $env:PATH }
$base = Join-Path ([IO.Path]::GetTempPath()) ('cabin-detail-' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
[void][IO.Directory]::CreateDirectory($base)
$script:shown = 0
$script:until = (Get-Date).AddMinutes(9)

function Save([string]$path, [string]$text) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $false))
}

# Printable ASCII, with every other character as its number.
function Plain([string]$text) {
    return [regex]::Replace($text, '[^\x20-\x7E]', { param($m) '{U+' + ('{0:X4}' -f [int]$m.Value[0]) + '}' })
}

# Builds the project in $dir. Returns the exit code and what was printed, with
# the longest line of build.ninja.
function Build([string]$dir) {
    Set-Location -LiteralPath $dir
    $global:LASTEXITCODE = -1
    $text = & $Cabin build -vv --cc $Compiler --cxx $Compiler 2>&1 | ForEach-Object { "$_" }
    $code = $global:LASTEXITCODE
    $longest = 0; $files = @()
    Get-ChildItem -LiteralPath $dir -Recurse -File -Force | ForEach-Object {
        if ($_.Name -eq 'build.ninja') {
            foreach ($line in [IO.File]::ReadLines($_.FullName)) { if ($line.Length -gt $longest) { $longest = $line.Length } }
        }
        if ($_.Name -match '\.rsp$') { $files += "$($_.Name) $($_.Length)" }
    }
    Set-Location -LiteralPath $script:base
    return @{ Code = $code; Text = $text; Longest = $longest; Files = $files }
}

function Report([string]$what, $run) {
    Write-Host "$what`: exit $($run.Code), longest line $($run.Longest), kept $($run.Files -join ', ')"
    if ($run.Code -ne 0 -and $script:shown -lt 12) {
        $script:shown++
        $run.Text | Where-Object { $_ -notmatch '^cabin: ' } | Select-Object -Last 25 | ForEach-Object {
            $line = Plain $_
            if ($line.Length -gt 700) { $line = $line.Substring(0, 350) + ' [...] ' + $line.Substring($line.Length - 350) }
            Write-Host "    $line"
        }
    }
}

function New-Dir { return Join-Path $script:base ([Guid]::NewGuid().ToString('N').Substring(0, 8)) }

function Get-Manifest([string]$targets) {
    return "[package]`nname = `"probe`"`nversion = `"0.1.0`"`ncxx-standard = `"c++17`"`n$targets"
}

# A library with one source for each character, and $more with ASCII names.
function Build-Names([int[]]$codes, [int]$more) {
    $dir = New-Dir
    $sources = @()
    foreach ($code in $codes) {
        $file = 'n{0:X4}{1}x.cc' -f $code, [char]$code
        Save (Join-Path $dir $file) ("int n{0:X4}() {{ return 0; }}`n" -f $code)
        $sources += "'$file'"
    }
    for ($i = 0; $i -lt $more; $i++) {
        $file = "a_source_with_a_long_name_that_makes_the_command_longer_$i.cc"
        Save (Join-Path $dir $file) "int a$i() { return 0; }`n"
        $sources += "'$file'"
    }
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest "[target.names]`ntype = `"library`"`nsources = [$($sources -join ', ')]`n")
    return Build $dir
}

# One source with a header from a directory for each character, and $more
# ASCII defines.
function Build-Dirs([int[]]$codes, [int]$more) {
    $dir = New-Dir
    $defines = @(); $dirs = @(); $includes = ''
    foreach ($code in $codes) {
        $name = 'i{0:X4}{1}x' -f $code, [char]$code
        Save (Join-Path $dir ('{0}/h{1:X4}.h' -f $name, $code)) "`n"
        $dirs += "'$name'"
        $includes += "#include `"h{0:X4}.h`"`n" -f $code
    }
    for ($i = 0; $i -lt $more; $i++) { $defines += "'A_DEFINE_THAT_MAKES_THE_COMMAND_LONGER_$i=$i'" }
    Save (Join-Path $dir 'one.cc') "${includes}int one() { return 0; }`n"
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest "[target.one]`ntype = `"library`"`nsources = ['one.cc']`ninclude-dirs = [$($dirs -join ', ')]`ndefines = [$($defines -join ', ')]`n")
    return Build $dir
}

# The characters of $codes with which the build fails or a tool says more than
# its usual lines, found by halves.
function Find-Codes([string]$what, [scriptblock]$build, [int[]]$codes) {
    if ((Get-Date) -gt $script:until) { Write-Host "$what`: out of time"; return }
    $run = & $build $codes
    $odd = @($run.Text | Where-Object { $_ -match 'warning|error' }).Count -gt 0
    if ($run.Code -eq 0 -and -not $odd) { return }
    if ($codes.Count -eq 1) {
        Report ("$what U+{0:X4}" -f $codes[0]) $run
        if ($run.Code -eq 0) { $run.Text | Where-Object { $_ -match 'warning|error' } | Select-Object -First 4 | ForEach-Object { Write-Host "    $(Plain $_)" } }
        return
    }
    $middle = [Math]::Floor($codes.Count / 2)
    Find-Codes $what $build $codes[0..($middle - 1)]
    Find-Codes $what $build $codes[$middle..($codes.Count - 1)]
}

$codes = 0xA0..0xAC + 0xAE..0x17F + 0x2000..0x206F + 0x3000..0x303F + 0xFF00..0xFF5F
$plain = 0x30..0x39 + 0x41..0x5A
$kana = 0x3041..0x3096 + 0x30A1..0x30FA
Write-Host "code page $([Text.Encoding]::Default.CodePage), compiler $([IO.Path]::GetFileNameWithoutExtension($Compiler))"

# Length alone, and length with non-ASCII text.
Report 'names, ASCII, short' (Build-Names $plain 0)
Report 'names, ASCII, long' (Build-Names $plain 250)
Report 'names, one other, long' (Build-Names @(0x3042) 250)
Report 'names, kana, short' (Build-Names $kana[0..39] 0)
Report 'names, kana, long' (Build-Names $kana 60)
Report 'compile, ASCII, 24 KiB' (Build-Dirs @(0x41) 500)
Report 'compile, ASCII, 40 KiB' (Build-Dirs @(0x41) 850)
Report 'compile, one other, 24 KiB' (Build-Dirs @(0x3042) 500)
Report 'compile, one other, 40 KiB' (Build-Dirs @(0x3042) 850)

# Characters by themselves, short and long.
Find-Codes 'directory' { param($c) Build-Dirs $c 0 } $codes
Find-Codes 'directory, long' { param($c) Build-Dirs $c 500 } $codes
Find-Codes 'name' { param($c) Build-Names $c 0 } (0xA0..0xAC + 0xAE..0xFF)
Find-Codes 'name' { param($c) Build-Names $c 0 } (0x2010..0x2027 + 0x202F..0x205F)
Find-Codes 'name' { param($c) Build-Names $c 0 } (0x3000..0x303F)

Set-Location -LiteralPath ([IO.Path]::GetTempPath())
Remove-Item -LiteralPath $base -Recurse -Force
exit 0
