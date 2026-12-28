param(
  [ValidateSet("closed", "open", "both")]
  [string]$State = "both",
  [string]$View = "iso",
  [int]$Size = 1280,
  [string]$OutDir = "",
  [switch]$NoGlb
)

$ErrorActionPreference = "Stop"
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent $scriptDir
if (-not $OutDir) { $OutDir = Join-Path $repoRoot "assets" }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

$scultaExe = (Get-Command sculta -ErrorAction SilentlyContinue).Source
if (-not $scultaExe) { $scultaExe = "C:\Users\Hans\.local\bin\sculta.exe" }
if (-not (Test-Path $scultaExe)) { throw "sculta executable not found" }

$baseScript = [System.IO.File]::ReadAllText((Join-Path $scriptDir "toll_gate.sculta"), [System.Text.Encoding]::UTF8)
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

$configs = @{
  closed = @{ gate_angle = "2.0";  car_x = "-86.0"; show_card = "1" }
  open   = @{ gate_angle = "72.0"; car_x = "72.0";  show_card = "0" }
}

$targets = if ($State -eq "both") { @("closed", "open") } else { @($State) }
foreach ($t in $targets) {
  $cfg = $configs[$t]
  $src = $baseScript
  $src = [regex]::Replace($src, '(?m)^gate_angle\s*=\s*[-0-9.]+', "gate_angle = $($cfg.gate_angle)")
  $src = [regex]::Replace($src, '(?m)^car_x\s*=\s*[-0-9.]+', "car_x = $($cfg.car_x)")
  $src = [regex]::Replace($src, '(?m)^show_card\s*=\s*[01]', "show_card = $($cfg.show_card)")
  if ($cfg.show_card -eq "0") {
    $src = [regex]::Replace($src, '(?s)# CARD_START.*?# CARD_END\r?\n?', '')
  }

  $tmpFile = Join-Path $env:TEMP "toll_gate_$t.sculta"
  [System.IO.File]::WriteAllText($tmpFile, $src, $utf8NoBom)

  $pngOut = Join-Path $OutDir "prototype-$t.png"
  $cmdArgs = @("eval", "--strict", "--critique", "--profile", "visual", "--scene", "--render", $pngOut, "--view", $View, "--size", "$Size")
  if (-not $NoGlb) {
    $glbOut = Join-Path $OutDir "prototype-$t.glb"
    $cmdArgs += @("--out", $glbOut)
  }
  $cmdArgs += $tmpFile

  Write-Host "=== Building state: $t ==="
  & $scultaExe @cmdArgs
  if ($LASTEXITCODE -ne 0) { Remove-Item $tmpFile -ErrorAction SilentlyContinue; throw "sculta eval failed for state '$t' (exit $LASTEXITCODE)" }
  Remove-Item $tmpFile -ErrorAction SilentlyContinue
}
