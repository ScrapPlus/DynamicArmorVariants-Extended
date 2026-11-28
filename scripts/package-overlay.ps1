# Packages the CI-built hardened DLL as an MO2 overlay for an existing
# Dynamic Armor Variants Extended install (only native code differs from upstream).
#
# Input:  dist\DynamicArmorVariants.dll (+ .pdb), committed by .github/workflows/build.yml
# Output: ..\Dist\DynamicArmorVariants-Extended-Hardened.zip and <zip>.meta
#
# Usage: .\scripts\package-overlay.ps1        (git pull first to get the latest CI build)
param(
    [string]$OutDir = (Join-Path $PSScriptRoot '..\..\Dist'),
    [string]$ModName = 'Dynamic Armor Variants Extended - Safety Hardening'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$dll = Join-Path $root 'dist\DynamicArmorVariants.dll'
$pdb = Join-Path $root 'dist\DynamicArmorVariants.pdb'
if (-not (Test-Path $dll)) { throw "missing $dll (run the CI build and git pull)" }

$ver = (Get-Item $dll).VersionInfo
$version = '{0}.{1}.{2}' -f $ver.FileMajorPart, $ver.FileMinorPart, $ver.FileBuildPart
$xmakeVer = [regex]::Match((Get-Content (Join-Path $root 'xmake.lua') -Raw), 'or "(\d+\.\d+\.\d+)"').Groups[1].Value
if ($xmakeVer -and $xmakeVer -ne $version) { throw "dist DLL is $version but xmake.lua says ${xmakeVer}: CI build is stale" }

$stage = Join-Path $env:TEMP 'dave-hardened-stage'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force "$stage\SKSE\Plugins" | Out-Null
Copy-Item $dll "$stage\SKSE\Plugins\"
if (Test-Path $pdb) { Copy-Item $pdb "$stage\SKSE\Plugins\" }
Set-Content "$stage\meta.ini" "[General]`r`nversion=$version`r`n" -Encoding ascii

$OutDir = (New-Item -ItemType Directory -Force $OutDir).FullName
$zip = Join-Path $OutDir 'DynamicArmorVariants-Extended-Hardened.zip'
if (Test-Path $zip) { Remove-Item $zip -Force }
& "$env:SystemRoot\System32\tar.exe" -a -cf $zip -C $stage SKSE meta.ini
if ($LASTEXITCODE -ne 0) { throw 'tar failed' }
Remove-Item $stage -Recurse -Force

$magic = [IO.File]::ReadAllBytes($zip)[0..3]
if (($magic -join ',') -ne '80,75,3,4') { throw "$zip is not a zip file" }

Set-Content "$zip.meta" @"
[General]
gameName=SkyrimSE
modid=0
name=$ModName
modName=$ModName
version=$version
installed=false
"@ -Encoding ascii

Write-Host "Packaged $zip (v$version)"
