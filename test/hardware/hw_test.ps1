#Requires -Version 7.0
<#
  ftdude Hardware-Testsuite  --  ATmega328P (Arduino Nano) via C232HD
  ===================================================================
  PowerShell-Variante, inhaltsgleich zu hw_test.py (29 Checks). Prueft die
  komplette ftdude-Funktionalitaet an echter Hardware und stellt den Chip
  danach automatisch wieder her.

  SICHERHEIT
    Vor den Schreibtests werden Flash + EEPROM gesichert und am Ende automatisch
    zurueckgeschrieben (auch bei Fehler/Ctrl-C, via finally). Der Nano bleibt exakt
    wie vorgefunden, inkl. Bootloader. Der Fuse-Test setzt nur EESAVE und revertiert
    sofort (harmlos/reversibel); riskante Bits werden nie angefasst. Mit -NoRestore
    bleibt das Test-Blink drauf (Bootloader dann weg -> Arduino-IDE "Bootloader brennen").

  POWERSHELL-FALLEN (hier bewusst vermieden)
    - Variablen in -U-Strings IMMER als ${var} klammern: "flash:v:$f:i" wuerde
      PowerShell als $f:i (scope-qualifiziert, leer!) fehldeuten; "flash:v:${f}:i" ist korrekt.
    - Relative Pfade, weil -U an ':' trennt (absolute C:\-Pfade zerlegen das).
    - Native-Aufrufe splatten mit @variable, nicht @(...).

  BEISPIELE
    .\hw_test.ps1 -Ftdude ..\..\build\Debug\ftdude.exe
    .\hw_test.ps1 -Ftdude ..\..\build\Debug\ftdude.exe -Sck 2000 -NoRestore -Yes
#>
param(
    [string]$Ftdude = "ftdude.exe",
    [string]$Prog    = "c232hd",
    [int]   $Sck     = 1000,
    [string]$Part    = "m328p",
    [switch]$NoRestore,
    [switch]$SkipFuseWrite,
    [switch]$Yes
)
$ErrorActionPreference = "Stop"

# ftdude zu absolutem Pfad aufloesen, BEVOR wir das Verzeichnis wechseln
$cmd = Get-Command $Ftdude -ErrorAction SilentlyContinue
if($cmd)                   { $Ftdude = $cmd.Source }
elseif(Test-Path $Ftdude) { $Ftdude = (Resolve-Path $Ftdude).Path }
else {
    $cand = @("..\..\build\Debug\ftdude.exe","..\..\build\Release\ftdude.exe","..\..\build\ftdude.exe","..\..\ftdude.exe") | ForEach-Object { Join-Path $PSScriptRoot $_ }
    $hit = $cand | Where-Object { Test-Path $_ } | Select-Object -First 1
    if($hit){ $Ftdude = (Resolve-Path $hit).Path }
    else { Write-Host "ftdude nicht gefunden: $Ftdude  (-Ftdude <pfad> angeben)" -ForegroundColor Red; exit 2 }
}

Push-Location $PSScriptRoot

$blinkHex = "fixtures\blink328.hex"
$blinkBin = "fixtures\blink328.bin"
$eeHex    = "fixtures\eeprom_test.hex"
$eeHex2   = "fixtures\eeprom_test2.hex"
$bkFlash  = "backup_flash.hex"
$bkEe     = "backup_eeprom.hex"
$rbHex    = "_rb.hex"
$rbBin    = "_rb.bin"
$rbEe     = "_rb_ee.hex"

$Common = @("-p",$Part); if($Prog){ $Common += @("-c",$Prog) }; $Common += @("--sck","$Sck")
$pflag  = @(); if($Prog){ $pflag = @("-c",$Prog) }

$script:pass=0; $script:fail=0; $script:skip=0
$didBackup = $false

function FF([string[]]$a){ $o = & $Ftdude @a 2>&1 | Out-String; [pscustomobject]@{ Out=$o; Code=$LASTEXITCODE } }
function FFval([string[]]$a){ $o = & $Ftdude @a 2>$null; (($o | Out-String).Trim()) }
function Pass([string]$n){ $script:pass++; Write-Host ("  [PASS] "+$n) -ForegroundColor Green }
function Fail([string]$n,[string]$i=""){ $script:fail++; Write-Host ("  [FAIL] "+$n+"   "+$i) -ForegroundColor Red }
function Skip([string]$n){ $script:skip++; Write-Host ("  [SKIP] "+$n) -ForegroundColor DarkYellow }
function Ok([string]$n,[bool]$c,[string]$i=""){ if($c){Pass $n}else{Fail $n $i} }
function Sec([string]$s){ Write-Host ""; Write-Host ("== "+$s+" ==") -ForegroundColor Cyan }
function HexToInt([string]$h){ [Convert]::ToInt32(($h.Trim() -replace '^0x',''),16) }
function BinPrefixEq([string]$ref,[string]$got){
    if(-not (Test-Path $got)){ return $false }
    $a=[System.IO.File]::ReadAllBytes((Resolve-Path $ref))
    $b=[System.IO.File]::ReadAllBytes((Resolve-Path $got))
    if($b.Length -lt $a.Length){ return $false }
    for($i=0;$i -lt $a.Length;$i++){ if($a[$i] -ne $b[$i]){ return $false } }
    return $true
}

Write-Host ("ftdude HW-Test  (Part=$Part, Prog=" + $(if($Prog){$Prog}else{'auto'}) + ", SCK=${Sck}kHz)") -ForegroundColor White
Write-Host ("ftdude: $Ftdude")

try {
    Sec "Preflight"
    $sig = FFval ($Common + @("-U","signature:r:-:h"))
    Write-Host ("  signature: " + $sig)
    if($sig -notmatch "0x1E"){ Write-Host "  Kein Ziel / keine Signatur -- Verkabelung pruefen. Abbruch." -ForegroundColor Red; return }
    if($sig -notmatch "0x1E 0x95 0x0F"){ Write-Host ("  WARNUNG: Signatur passt nicht zu m328p (" + $sig + ").") -ForegroundColor Yellow; if(-not $Yes){ return } }
    if(-not $Yes){
        Write-Host ""
        Write-Host "Diese Suite SCHREIBT Flash/EEPROM/EESAVE auf den Chip (mit Backup+Restore am Ende)." -ForegroundColor Yellow
        if((Read-Host "Fortfahren? [y/N]") -notmatch '^[yY]'){ Write-Host "Abgebrochen."; return }
    }

    Sec "Backup (Flash + EEPROM)"
    $r = FF ($Common + @("--dump",$bkFlash));     Ok "flash backup"  (($r.Code -eq 0) -and (Test-Path $bkFlash)) ("code="+$r.Code)
    $r = FF ($Common + @("--eeprom-dump",$bkEe)); Ok "eeprom backup" (($r.Code -eq 0) -and (Test-Path $bkEe))    ("code="+$r.Code)
    if(-not (Test-Path $bkFlash)){ Write-Host "  Backup fehlgeschlagen -- ohne Backup keine Schreibtests. Abbruch." -ForegroundColor Red; return }
    $didBackup = $true
    $hfOrig = FFval ($Common + @("-U","hfuse:r:-:h"))
    Write-Host ("  fuses: lfuse=" + (FFval ($Common+@("-U","lfuse:r:-:h"))) + " hfuse=" + $hfOrig + " efuse=" + (FFval ($Common+@("-U","efuse:r:-:h"))))

    Sec "Identitaet + Fuses lesen"
    Ok "signature = 1E 95 0F" ($sig -match "0x1E 0x95 0x0F")
    Ok "--id" ((FF ($Common + @("--id"))).Code -eq 0)
    Ok "--fuses (Decode-Tabelle)" ((FF ($Common + @("--fuses"))).Code -eq 0)
    $lf = FFval ($Common+@("-U","lfuse:r:-:h")); Ok "-U lfuse:r liefert Hexwert" ($lf -match '^0x[0-9A-Fa-f]{2}$') ("got '"+$lf+"'")
    $multi = FFval ($Common+@("-U","hfuse:r:-:h","-U","lfuse:r:-:h")); Ok "mehrere -U (2 Werte)" ((($multi -split "\r?\n" | Where-Object { $_ -match '0x' }).Count) -ge 2) ("got '"+($multi -replace "\r?\n","|")+"'")

    Sec "Flash (Intel-HEX)"
    $r = FF ($Common + @("--flash",$blinkHex));          Ok "--flash blink (+auto-verify)" (($r.Code -eq 0) -and ($r.Out -match "verified")) ("code="+$r.Code)
    $r = FF ($Common + @("-U","flash:v:${blinkHex}:i"));  Ok "-U flash:v (standalone verify)" ($r.Code -eq 0) ("code="+$r.Code)
    $d1 = (FF ($Common + @("--dump",$rbHex))).Code
    $r  = FF ($Common + @("-U","flash:v:${rbHex}:i"));    Ok "--dump round-trip (Chip == Dump)" (($d1 -eq 0) -and ($r.Code -eq 0))
    $r  = FF ($Common + @("--verify",$rbHex));            Ok "--verify (Convenience)" ($r.Code -eq 0)

    Sec "Flash (Rohbinaer)"
    $w = (FF ($Common + @("-U","flash:w:${blinkBin}:r"))).Code
    $r = FF ($Common + @("-U","flash:v:${blinkHex}:i"));  Ok "-U flash:w:...:r == HEX" (($w -eq 0) -and ($r.Code -eq 0)) ("w="+$w)
    $w = (FF ($Common + @("--flash-bin",$blinkBin))).Code
    $r = FF ($Common + @("-U","flash:v:${blinkHex}:i"));  Ok "--flash-bin == HEX" (($w -eq 0) -and ($r.Code -eq 0)) ("w="+$w)
    $r = (FF ($Common + @("--dump-bin",$rbBin))).Code;    Ok "--dump-bin round-trip" (($r -eq 0) -and (BinPrefixEq $blinkBin $rbBin)) ("code="+$r)
    $r = (FF ($Common + @("-U","flash:r:${rbBin}:r"))).Code; Ok "-U flash:r:...:r round-trip" (($r -eq 0) -and (BinPrefixEq $blinkBin $rbBin)) ("code="+$r)

    Sec "-D (kein Auto-Erase)"
    $r = FF ($Common + @("-D","--flash",$blinkHex));      Ok "-D flash (ueberspringt Erase, verify ok)" (($r.Code -eq 0) -and ($r.Out -match "Skipping chip erase")) ("code="+$r.Code)

    Sec "EEPROM"
    $r = FF ($Common + @("--eeprom",$eeHex));             Ok "--eeprom write (+auto-verify)" (($r.Code -eq 0) -and ($r.Out -match "verified")) ("code="+$r.Code)
    $r = FF ($Common + @("--eeprom-verify",$eeHex));      Ok "--eeprom-verify" ($r.Code -eq 0)
    $r = FF ($Common + @("--eeprom",$eeHex));             Ok "read-diff: unveraendert -> 0 changed" ($r.Out -match "0 changed") ($r.Out.Trim())
    $r = FF ($Common + @("--eeprom",$eeHex2));            Ok "read-diff: 3 Bytes anders -> 3 changed" ($r.Out -match "3 changed") ($r.Out.Trim())
    $ed = (FF ($Common + @("--eeprom-dump",$rbEe))).Code
    $r  = FF ($Common + @("--eeprom-verify",$rbEe));      Ok "EEPROM dump round-trip" (($ed -eq 0) -and ($r.Code -eq 0))

    Sec "Fuses per Name (--fuses-set)"
    $r = FF ($Common + @("--fuses-set","EESAVE=0","-n"))
    $hfDry = FFval ($Common+@("-U","hfuse:r:-:h"))
    Ok "--fuses-set -n (Dry-Run, KEINE Aenderung)" (($r.Out -match "\[dry-run\]") -and ($hfDry -eq $hfOrig)) ("hfuse="+$hfDry)
    if($SkipFuseWrite){ Skip "--fuses-set EESAVE toggle (echtes Schreiben)" }
    else {
        $r  = FF ($Common + @("--fuses-set","EESAVE=0"))
        $v0 = HexToInt (FFval ($Common+@("-U","hfuse:r:-:h")))
        Ok "--fuses-set EESAVE=0 setzt hfuse Bit 3" (($r.Code -eq 0) -and ((($v0 -shr 3) -band 1) -eq 0))
        $r  = FF ($Common + @("--fuses-set","EESAVE=1"))
        $v1 = FFval ($Common+@("-U","hfuse:r:-:h"))
        Ok "--fuses-set EESAVE=1 revertiert (== Original $hfOrig)" (($r.Code -eq 0) -and ($v1 -eq $hfOrig)) ("hfuse="+$v1)
    }

    Sec "Flags (-q / -n / -B)"
    $r = FF ($Common + @("-q","--id"));                  Ok "-q unterdrueckt Banner" ($r.Out -notmatch "ftdude v")
    $dry = (FF ($Common + @("-n","--flash",$blinkHex))).Out -match "\[dry-run\]"
    $r   = FF ($Common + @("-U","flash:v:${blinkHex}:i"))
    Ok "-n Trockenlauf (Meldung + nichts geschrieben)" ($dry -and ($r.Code -eq 0)) ("dry="+$dry+" verify="+$r.Code)
    $r = FF (@("-p",$Part) + $pflag + @("-B","500kHz","--id")); Ok "-B 500kHz --id" ($r.Code -eq 0) ("code="+$r.Code)

    Sec "Fehlerfaelle / Sicherheit"
    $r = FF (@("-p","m8") + $pflag + @("--sck","$Sck","--flash",$blinkHex)); Ok "falsches -p wird abgelehnt (sig mismatch)" (($r.Code -ne 0) -and ($r.Out -match "signature mismatch")) ("code="+$r.Code)
    $r = FF @("-p","?");                                 Ok "-p ? listet Teile (m2560 dabei)" ($r.Out -match "m2560")
}
finally {
    Sec "Restore"
    if(-not $didBackup){
        Write-Host "  (kein Backup in diesem Lauf -- nichts zu restaurieren)" -ForegroundColor DarkGray
    } elseif($NoRestore){
        Write-Host "  -NoRestore: Test-Blink + EEPROM bleiben auf dem Chip." -ForegroundColor Yellow
        Write-Host "  Bootloader ist damit weg -> Arduino-IDE 'Werkzeuge > Bootloader brennen' holt ihn zurueck." -ForegroundColor Yellow
    } else {
        if(Test-Path $bkFlash){ $ra = $Common + @("--flash",$bkFlash);  & $Ftdude @ra 2>&1 | Out-Null; Write-Host "  Flash wiederhergestellt (inkl. Bootloader)" -ForegroundColor Cyan }
        if(Test-Path $bkEe){    $rc = $Common + @("--eeprom",$bkEe);     & $Ftdude @rc 2>&1 | Out-Null; Write-Host "  EEPROM wiederhergestellt" -ForegroundColor Cyan }
    }
    Remove-Item -ErrorAction SilentlyContinue $rbHex,$rbBin,$rbEe
    Write-Host ""
    Write-Host ("Ergebnis: {0} PASS, {1} FAIL, {2} SKIP" -f $script:pass,$script:fail,$script:skip) -ForegroundColor White
    if($script:fail -eq 0 -and $script:pass -gt 0){ Write-Host "Alle Tests bestanden." -ForegroundColor Green }
    Pop-Location
}
if($script:fail -gt 0){ exit 1 } else { exit 0 }
