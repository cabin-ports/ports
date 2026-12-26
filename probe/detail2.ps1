# Finds out why a long command with non-ASCII names or defines fails: the
# length, the names or one character. Takes the parameters of check2.ps1.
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
$gnu = $Compiler -match 'g\+\+(\.exe)?$'
$folder = Split-Path -Parent $Compiler
if ($folder) { $env:PATH = $folder + [IO.Path]::PathSeparator + $env:PATH }
$select = @('--cc', $(if ($gnu) { $Compiler -replace 'g\+\+(\.exe)?$', 'gcc$1' } else { $Compiler }), '--cxx', $Compiler)
if ($gnu -and $env:OS -eq 'Windows_NT') { $select += @('--target', 'x86_64-w64-mingw32') }
$base = Join-Path ([IO.Path]::GetTempPath()) ('cabin-check-' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
[void][IO.Directory]::CreateDirectory($base)

function Save([string]$path, [string]$text, $encoding = (New-Object Text.UTF8Encoding $false)) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    [IO.File]::WriteAllText($path, $text, $encoding)
}

# Printable ASCII, with every other character as its number.
function Plain([string]$text) {
    return [regex]::Replace($text, '[^\x20-\x7E]', { param($m) '{U+' + ('{0:X4}' -f [int]$m.Value[0]) + '}' })
}

function New-Dir { return Join-Path $script:base ([Guid]::NewGuid().ToString('N').Substring(0, 8)) }

# The exit code and the text of a command; -1 if it does not start.
function Run([string]$exe, [string[]]$arguments) {
    $global:LASTEXITCODE = -1
    try { $text = @(& $exe @arguments 2>&1 | ForEach-Object { "$_" }) } catch { $text = @("$_") }
    return @{ Code = $global:LASTEXITCODE; Text = $text }
}

function Show([string[]]$text, [int]$lines) {
    $text | Where-Object { $_ -and $_ -notmatch '^cabin: ' } | Select-Object -Last $lines | ForEach-Object {
        $line = Plain $_
        if ($line.Length -gt 500) { $line = $line.Substring(0, 250) + ' [...] ' + $line.Substring($line.Length - 250) }
        Write-Host "    $line"
    }
}

# Builds the project in $dir, starts its program and reports both.
function Report([string]$what, [string]$dir) {
    Set-Location -LiteralPath $dir
    $run = Run $Cabin (@('build', '-vv') + $script:select)
    Set-Location -LiteralPath $script:base
    $longest = 0; $kept = @(); $app = $null
    Get-ChildItem -LiteralPath $dir -Recurse -File -Force | ForEach-Object {
        if ($_.Name -eq 'build.ninja') {
            foreach ($line in [IO.File]::ReadLines($_.FullName)) { if ($line.Length -gt $longest) { $longest = $line.Length } }
        }
        if ($_.Name -match '\.rsp$') { $kept += "$($_.Name) $($_.Length)" }
        if ($_.Name -eq 'app.exe' -or $_.Name -eq 'app') { $app = $_.FullName }
    }
    $result = 'failed'
    if ($run.Code -eq 0) { $result = if ($app -and (Run $app @()).Code -eq 0) { 'built' } else { 'WRONG PROGRAM' } }
    Write-Host "$what`: $result, exit $($run.Code), longest line $longest, kept $($kept -join ', ')"
    if ($run.Code -ne 0) { Show $run.Text 14 }
}

function Get-Manifest([string]$targets) {
    return "[package]`nname = `"probe`"`nversion = `"0.1.0`"`ncxx-standard = `"c++17`"`n$targets"
}

# $count sources with $character in their names, in a library or in the program.
function New-Names([string]$character, [int]$count, [bool]$library) {
    $dir = New-Dir
    $sources = @(); $declarations = ''; $sum = '0'
    for ($i = 0; $i -lt $count; $i++) {
        $file = "a_source_with_a_long_name_$i${character}x.cc"
        Save (Join-Path $dir $file) "int a$i() { return 0; }`n"
        $sources += "'$file'"
        $declarations += "int a$i();`n"
        $sum += " + a$i()"
    }
    Save (Join-Path $dir 'main.cc') "${declarations}int main() { return $sum; }`n"
    $app = if ($library) { "sources = ['main.cc']`ndeps = ['names']`n[target.names]`ntype = 'library'`nsources = [$($sources -join ', ')]" } else { "sources = ['main.cc', $($sources -join ', ')]" }
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest "[target.app]`ntype = 'executable'`n$app`n")
    return $dir
}

# A program with $count defines; it returns 0 if the text arrives.
function New-Defines([string]$character, [int]$count) {
    $dir = New-Dir
    $defines = @("'TEXT=`"a$character`"'")
    for ($i = 0; $i -lt $count; $i++) { $defines += "'A_DEFINE_THAT_MAKES_THE_COMMAND_LONGER_$i=$i'" }
    $bytes = -join ([Text.Encoding]::UTF8.GetBytes("a$character") | ForEach-Object { '\x{0:x2}' -f $_ })
    Save (Join-Path $dir 'main.cc') "#include <cstring>`nint main() { return std::strcmp(TEXT, `"$bytes`") != 0; }`n"
    Save (Join-Path $dir 'cabin.toml') (Get-Manifest "[target.app]`ntype = 'executable'`nsources = ['main.cc']`ndefines = [$($defines -join ', ')]`n")
    return $dir
}

$page = [Text.Encoding]::Default
Write-Host "code page $($page.CodePage), compiler $Compiler"

if ($gnu) {
    # A character that the code page has.
    $own = [string][char](0x3042, 0x4E00, 0xAC00, 0xE9 | Where-Object { $page.GetString($page.GetBytes([string][char]$_)) -ceq [string][char]$_ } | Select-Object -First 1)
    Write-Host "own character: $(Plain $own)"
    Report 'library, ASCII, short' (New-Names '' 20 $true)
    Report 'library, ASCII, long' (New-Names '' 250 $true)
    Report 'library, own, short' (New-Names $own 20 $true)
    Report 'library, own, long' (New-Names $own 250 $true)
    Report 'program, ASCII, long' (New-Names '' 250 $false)
    Report 'program, own, short' (New-Names $own 20 $false)
    Report 'program, own, long' (New-Names $own 250 $false)
    Report 'defines, own, 24 KiB' (New-Defines $own 480)
    Report 'defines, ASCII, 40 KiB' (New-Defines '' 820)
    Report 'defines, own, 40 KiB' (New-Defines $own 820)
} else {
    Report 'program, ASCII, long' (New-Names '' 320 $false)
    Report 'program, ASCII space, long' (New-Names ' ' 320 $false)
    Report 'program, U+3042, long' (New-Names ([string][char]0x3042) 320 $false)
    Report 'program, U+3000, short' (New-Names ([string][char]0x3000) 20 $false)
    Report 'program, U+3000, long' (New-Names ([string][char]0x3000) 320 $false)

    # The tools by themselves, with one character at a time in the names of
    # copies of one object. A file with a line for each tool:
    #   driver: as Cabin writes it for this compiler
    #   link 16: as clang-cl writes it for link, UTF-16 on one line
    #   link 8:  the same in UTF-8
    #   lines:   UTF-16 with one name on a line
    $dir = New-Dir
    Save (Join-Path $dir 'empty.cc') "static int unused;`n"
    Save (Join-Path $dir 'main.cc') "int main() { return 0; }`n"
    Set-Location -LiteralPath $dir
    Show (Run $Compiler @('/nologo', '/c', 'empty.cc', 'main.cc')).Text 5
    $utf8 = New-Object Text.UTF8Encoding $true
    $utf16 = New-Object Text.UnicodeEncoding $false, $true
    $characters = @(0x61, 0x20, 0x3042, 0xA0, 0x1680, 0x180E) + 0x2000..0x200B + 0x2028, 0x2029, 0x202F, 0x205F, 0x3000
    foreach ($code in $characters) {
        foreach ($count in 3, 320) {
            $folder = Join-Path $dir ('o{0:X4}_{1}' -f $code, $count)
            [void][IO.Directory]::CreateDirectory($folder)
            $names = @(for ($i = 0; $i -lt $count; $i++) {
                $name = Join-Path $folder "an_object_with_a_long_name_that_makes_the_command_longer_$i$([char]$code)x.obj"
                [IO.File]::Copy((Join-Path $dir 'empty.obj'), $name)
                $name
            }) + (Join-Path $dir 'main.obj')
            $app = Join-Path $folder 'app.exe'
            $quoted = $names | ForEach-Object { "`"$_`"" }
            $escaped = $names | ForEach-Object { "`"$($_ -replace '\\', '\\')`"" }
            $out = "`"-out:$($app -replace '\\', '\\')`" `"-nologo`" `"/SUBSYSTEM:CONSOLE`""
            Save (Join-Path $folder 'driver.rsp') "/nologo $($quoted -join ' ') /Fe$app /link /SUBSYSTEM:CONSOLE" $utf8
            Save (Join-Path $folder 'link16.rsp') "$out $($escaped -join ' ') " $utf16
            Save (Join-Path $folder 'link8.rsp') "$out $($escaped -join ' ') " $utf8
            Save (Join-Path $folder 'lines.rsp') "$out`r`n$($quoted -join "`r`n")`r`n" $utf16
            foreach ($case in @(@('driver', $Compiler), @('link16', 'link'), @('link8', 'link'), @('lines', 'link'))) {
                Remove-Item -LiteralPath $app -Force -ErrorAction SilentlyContinue
                $run = Run $case[1] @("@$folder$([IO.Path]::DirectorySeparatorChar)$($case[0]).rsp")
                $works = (Test-Path -LiteralPath $app) -and (Run $app @()).Code -eq 0
                if ($run.Code -ne 0 -or -not $works -or $code -eq 0x61) {
                    Write-Host ("U+{0:X4}, {1} objects, {2}: exit {3}, program {4}" -f $code, $count, $case[0], $run.Code, $works)
                    if ($run.Code -ne 0) { Show $run.Text 2 }
                }
            }
        }
    }
    Write-Host 'characters done'
}

Set-Location -LiteralPath ([IO.Path]::GetTempPath())
Remove-Item -LiteralPath $base -Recurse -Force
exit 0
