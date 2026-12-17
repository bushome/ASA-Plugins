param(
    [Parameter(Mandatory = $true)][string]$Manifest
)
$ErrorActionPreference = 'Stop'
$raw = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $Manifest).Path)
$info = ConvertFrom-Json -InputObject $raw
# PluginInfo versions are numeric JSON. Preserve the exact decimal spelling:
# PowerShell converts 2.0 to 2, and 1.10 to 1.1, when a number becomes a string.
$match = [regex]::Match($raw, '(?i)"Version"\s*:\s*(?<version>[0-9]+(?:\.[0-9]+){0,3})\s*(?=[,}])')
if (!$match.Success -or $null -eq $info.Version -or $info.Version -is [string]) {
    throw "Invalid or missing numeric Version in $Manifest."
}
$version = $match.Groups['version'].Value
$parts = @($version.Split('.'))
foreach ($part in $parts) {
    if ([long]$part -gt 65535) { throw "Version component exceeds 65535 in $Manifest." }
}
while ($parts.Count -lt 4) { $parts += '0' }
[pscustomobject]@{
    Version = $version
    FileVersion = $parts -join '.'
}
