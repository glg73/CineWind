<#
Created by Gianluigi Antonelli.

Free software for creative, educational and research purposes,
developed for audio, cinema and multimedia applications.

Distributed under the GNU Affero General Public License.

Copyright (C) 2026 Gianluigi Antonelli.
#>

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$CertificateBase64,

    [Parameter(Mandatory = $true)]
    [string]$CertificatePassword,

    [Parameter(Mandatory = $true)]
    [string[]]$File
)

$ErrorActionPreference = 'Stop'

$signTool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Recurse -Filter 'signtool.exe' |
    Where-Object { $_.FullName -match '\\x64\\signtool\.exe$' } |
    Sort-Object FullName -Descending |
    Select-Object -First 1

if ($null -eq $signTool) {
    throw 'signtool.exe was not found.'
}

$certificatePath = Join-Path $env:RUNNER_TEMP 'cinewind-signing-certificate.pfx'

try {
    [System.IO.File]::WriteAllBytes($certificatePath, [System.Convert]::FromBase64String($CertificateBase64))

    foreach ($path in $File) {
        if (-not (Test-Path -LiteralPath $path)) {
            throw "File to sign was not found: $path"
        }

        & $signTool.FullName sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 /f $certificatePath /p $CertificatePassword $path
        if ($LASTEXITCODE -ne 0) {
            throw "Signing failed: $path"
        }

        $signature = Get-AuthenticodeSignature -FilePath $path
        if ($signature.Status -ne 'Valid') {
            throw "Signature validation failed for $path: $($signature.Status)"
        }
    }
}
finally {
    if (Test-Path -LiteralPath $certificatePath) {
        Remove-Item -LiteralPath $certificatePath -Force
    }
}
