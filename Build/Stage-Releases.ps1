[CmdletBinding()]
param(
    [ValidateSet('Both', 'ArkShop', 'Permissions')][string]$Plugin = 'Both',
    [string]$OutputRoot,
    [switch]$IncludeSymbols
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (!$OutputRoot) { $OutputRoot = Join-Path $repo 'ReleaseStaging' }
$names = if ($Plugin -eq 'Both') { @('ArkShop', 'Permissions') } else { @($Plugin) }

# Validate every requested DLL before creating any packages. Never update an
# existing release directory or ZIP in place.
$plans = @()
foreach ($name in $names) {
    $manifest = Join-Path $repo "$name/Configs/PluginInfo.json"
    $expected = & (Join-Path $PSScriptRoot 'GetPluginVersion.ps1') -Manifest $manifest
    $config = if ($name -eq 'Permissions') { 'Ark' } else { 'Release' }
    $dll = Join-Path $repo "$name/x64/$config/$name.dll"
    if (!(Test-Path -LiteralPath $dll -PathType Leaf)) { throw "Build $name ($config/x64) first: $dll" }
    $actual = (Get-Item -LiteralPath $dll).VersionInfo
    if ($actual.ProductVersion -cne $expected.Version -or $actual.FileVersion -cne $expected.FileVersion) {
        throw "$name DLL version mismatch: expected $($expected.Version) / $($expected.FileVersion); found $($actual.ProductVersion) / $($actual.FileVersion). Rebuild before staging."
    }

    $versionDir = Join-Path $OutputRoot $expected.Version
    $dir = Join-Path $versionDir $name
    $zip = Join-Path $versionDir "$name.zip"
    if ((Test-Path -LiteralPath $dir) -or (Test-Path -LiteralPath $zip)) {
        throw "Release staging already exists for $name at $versionDir. Choose a fresh -OutputRoot to preserve existing files."
    }
    $pdb = [IO.Path]::ChangeExtension($dll, '.pdb')
    if ($IncludeSymbols -and !(Test-Path -LiteralPath $pdb -PathType Leaf)) { throw "Missing requested symbol file: $pdb" }
    $plans += [pscustomobject]@{ Name = $name; Version = $expected.Version; Dll = $dll; Pdb = $pdb; Manifest = $manifest; Dir = $dir; Zip = $zip }
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
foreach ($plan in $plans) {
    New-Item -ItemType Directory -Path $plan.Dir -Force | Out-Null
    Copy-Item -LiteralPath $plan.Dll -Destination $plan.Dir
    if ($IncludeSymbols) { Copy-Item -LiteralPath $plan.Pdb -Destination $plan.Dir }
    Get-ChildItem -LiteralPath (Split-Path -Parent $plan.Manifest) -File | Copy-Item -Destination $plan.Dir
    Compress-Archive -LiteralPath $plan.Dir -DestinationPath $plan.Zip

    # Compare the actual archived DLL and manifest bytes with the build inputs.
    # This prevents a stale staging manifest from being distributed accidentally.
    $archive = [IO.Compression.ZipFile]::OpenRead($plan.Zip)
    try {
        foreach ($item in @(@{ File = $plan.Dll; Entry = "$($plan.Name)/$($plan.Name).dll" },
                             @{ File = $plan.Manifest; Entry = "$($plan.Name)/PluginInfo.json" })) {
            $entries = @($archive.Entries | Where-Object { $_.FullName.Replace('\', '/') -eq $item.Entry })
            if ($entries.Count -ne 1) { throw "Missing or duplicate ZIP entry: $($item.Entry)" }
            $stream = $entries[0].Open()
            $sha = [Security.Cryptography.SHA256]::Create()
            try { $hash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '') }
            finally { $sha.Dispose(); $stream.Dispose() }
            if ($hash -ne (Get-FileHash -LiteralPath $item.File -Algorithm SHA256).Hash) {
                throw "Packaged file does not match source: $($item.Entry)"
            }
        }
    }
    finally { $archive.Dispose() }
    Write-Host "Verified $($plan.Name) $($plan.Version): $($plan.Zip)"
    Get-FileHash -LiteralPath $plan.Zip -Algorithm SHA256
}
