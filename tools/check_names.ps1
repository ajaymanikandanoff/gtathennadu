# Naming guard for GTA THENNADU.
# Fails if forbidden names appear in project source or docs. Run before every commit/delivery.
$root  = Split-Path -Parent $PSScriptRoot
$docs  = Join-Path (Split-Path -Parent $root) 'docs'
$forbidden = @('Asvika', 'Afifa')
$skipDirs  = @('Binaries', 'Intermediate', 'Saved', 'DerivedDataCache', '.git')
$exts      = @('.cpp', '.h', '.cs', '.ini', '.json', '.csv', '.txt', '.md', '.uproject', '.po', '.xml', '.ps1')

$scanned = 0
$hits = 0
foreach ($dir in @($root, $docs)) {
    if (-not (Test-Path $dir)) { continue }
    $files = Get-ChildItem -LiteralPath $dir -Recurse -File -ErrorAction SilentlyContinue | Where-Object {
        $p = $_.FullName.Split([IO.Path]::DirectorySeparatorChar)
        $ext = $exts -contains $_.Extension.ToLower()
        $skip = @($p | Where-Object { $skipDirs -contains $_ }).Count -gt 0
        $ext -and -not $skip -and $_.Name -ne 'check_names.ps1'
    }
    foreach ($f in $files) {
        $scanned++
        foreach ($w in $forbidden) {
            $m = Select-String -LiteralPath $f.FullName -Pattern $w -SimpleMatch -ErrorAction SilentlyContinue
            foreach ($x in $m) { "FORBIDDEN '$w' at $($f.FullName):$($x.LineNumber)"; $hits++ }
        }
    }
}
"Scanned $scanned files."
if ($hits -gt 0) { "FAIL: $hits forbidden name hit(s)"; exit 1 }
if ($scanned -eq 0) { "FAIL: scanned nothing - check paths"; exit 1 }
"OK: no forbidden names found"
