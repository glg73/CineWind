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
    [string]$SetupPath,
    [ValidateSet('Coordinator', 'User')]
    [string]$Mode = 'Coordinator',
    [string]$TestRoot,
    [string]$NetworkSetup,
    [switch]$ProbeOnly
)

$ErrorActionPreference = 'Stop'
$results = [System.Collections.Generic.List[object]]::new()

if ($env:GITHUB_ACTIONS -ne 'true') {
    throw 'This installer check is restricted to disposable GitHub Actions runners.'
}

function Invoke-InstallerProcess([string]$Executable, [string[]]$Arguments) {
    $process = Start-Process -FilePath $Executable -ArgumentList $Arguments -PassThru
    if (-not $process.WaitForExit(90000)) {
        $process.Kill($true)
        throw "Installer did not finish within 90 seconds: $Executable"
    }
    if ($process.ExitCode -ne 0) {
        throw "Installer exited with code $($process.ExitCode): $Executable"
    }
}

function Test-Standalone([string]$Executable) {
    $process = Start-Process -FilePath $Executable -WorkingDirectory $env:WINDIR -PassThru
    try {
        if (-not $process.WaitForInputIdle(15000)) { throw 'CineWind did not finish GUI initialization' }
        Start-Sleep -Seconds 5
        $process.Refresh()
        if ($process.HasExited) { throw "CineWind exited during startup: $($process.ExitCode)" }
        if ($process.MainWindowHandle -eq 0 -or -not $process.Responding) {
            throw 'CineWind has no responsive main window'
        }
        if ($process.MainWindowTitle -notlike '*CineWind*') {
            throw "Unexpected main window: $($process.MainWindowTitle)"
        }
        $title = $process.MainWindowTitle
        if (-not $process.CloseMainWindow() -or -not $process.WaitForExit(10000)) {
            throw 'CineWind did not close normally'
        }
        if ($process.ExitCode -ne 0) { throw "CineWind exited with code $($process.ExitCode)" }
        return $title
    }
    finally {
        if (-not $process.HasExited) { $process.Kill($true) }
        $process.Dispose()
    }
}

function Test-VST3([string]$Module) {
    $handle = [System.Runtime.InteropServices.NativeLibrary]::Load($Module)
    try {
        $factory = [IntPtr]::Zero
        if (-not [System.Runtime.InteropServices.NativeLibrary]::TryGetExport($handle, 'GetPluginFactory', [ref]$factory)) {
            throw 'The installed VST3 does not export GetPluginFactory'
        }
    }
    finally {
        [System.Runtime.InteropServices.NativeLibrary]::Free($handle)
    }
}

function Get-Uninstaller([bool]$AllUsers, [string]$AppId = '{2A3CA0C2-BA42-4A6C-89F1-0D843F5522A0}') {
    $hive = if ($AllUsers) { 'HKLM:' } else { 'HKCU:' }
    $entry = Get-ItemProperty -LiteralPath "$hive\Software\Microsoft\Windows\CurrentVersion\Uninstall\${AppId}_is1"
    $match = [regex]::Match($entry.UninstallString, '^"([^"]+)"')
    if (-not $match.Success -or -not (Test-Path -LiteralPath $match.Groups[1].Value)) {
        throw "Registered uninstaller missing: $($entry.UninstallString)"
    }
    Write-Host "Registered uninstaller: $($match.Groups[1].Value)"
    return $match.Groups[1].Value
}

function Test-Installation([string]$Origin, [string]$Components, [bool]$AllUsers = $false) {
    $scope = if ($AllUsers) { 'all-users' } else { 'current-user' }
    $label = "$scope-$Origin-$($Components.Replace(',', '-'))"
    $source = if ($Origin -eq 'network') { $NetworkSetup } else { $SetupPath }
    $installLog = Join-Path $TestRoot "$label-install.log"
    $appDir = if ($AllUsers) { Join-Path $env:ProgramFiles 'CineWind' } else { Join-Path $env:LOCALAPPDATA 'Programs\CineWind' }
    $vstDir = if ($AllUsers) { Join-Path $env:CommonProgramFiles 'VST3\CineWind.vst3' } else { Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3\CineWind.vst3' }
    $app = Join-Path $appDir 'CineWind.exe'
    $vst = Join-Path $vstDir 'Contents\x86_64-win\CineWind.vst3'
    $expected = Get-Content (Join-Path $TestRoot 'expected.json') -Raw | ConvertFrom-Json
    $arguments = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/TYPE=custom', "/COMPONENTS=$Components", ('/LOG="{0}"' -f $installLog))
    if ($AllUsers) { $arguments += '/ALLUSERS' }
    # No /CURRENTUSER override: this also tests the installer's actual default.
    Invoke-InstallerProcess $source $arguments
    $hasApp = $Components.Split(',') -contains 'standalone'
    $hasVST = $Components.Split(',') -contains 'vst3'
    if ((Test-Path -LiteralPath $app) -ne $hasApp) { throw "Wrong standalone selection: $label" }
    if ((Test-Path -LiteralPath $vst) -ne $hasVST) { throw "Wrong VST3 selection: $label" }
    $title = $null
    if ($hasApp) {
        if ((Get-FileHash -LiteralPath $app).Hash -ne $expected.app) { throw 'Installed app differs from the build' }
        $title = Test-Standalone $app
    }
    if ($hasVST) {
        if ((Get-FileHash -LiteralPath $vst).Hash -ne $expected.vst3) { throw 'Installed VST3 differs from the build' }
        Test-VST3 $vst
    }
    $uninstaller = Get-Uninstaller $AllUsers
    Invoke-InstallerProcess $uninstaller @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', ('/LOG="{0}"' -f (Join-Path $TestRoot "$label-uninstall.log")))
    if ((Test-Path -LiteralPath $app) -or (Test-Path -LiteralPath $vst)) { throw "Uninstall left a payload: $label" }
    # Inno's final executable cleanup can finish after its main process exits.
    $cleanupDeadline = (Get-Date).AddSeconds(10)
    while ((Test-Path -LiteralPath $uninstaller) -and (Get-Date) -lt $cleanupDeadline) { Start-Sleep -Milliseconds 100 }
    $results.Add([pscustomobject]@{
        scope = $scope; origin = $Origin; components = $Components
        responsive_window = $title; vst3_loaded = $hasVST; uninstall = 'passed'
    })
    Write-Host "PASS: $label"
}

if ($Mode -eq 'User') {
    $identity = [System.Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = [System.Security.Principal.WindowsPrincipal]::new($identity)
    if ($principal.IsInRole([System.Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'The per-user test must run without administrator privileges'
    }
    Write-Host "Testing as a standard Windows user: $($identity.Name)"
    # A credentialed PowerShell process inherits the coordinator's environment.
    # Let Windows reconstruct the profile folders from this user's token.
    Add-Type -Path (Join-Path $TestRoot 'CineWindUserEnvironment.dll')
    [CineWindUserEnvironment]::Apply($identity.Token)
    $localData = [System.Environment]::GetEnvironmentVariable('LOCALAPPDATA')
    Write-Host "Standard-user local data: $localData"
    New-Item -ItemType Directory -Path $env:TEMP -Force | Out-Null
    if ($ProbeOnly) {
        if (-not (Test-Path -LiteralPath $NetworkSetup)) { throw 'Standard user cannot read the network source' }
        Invoke-InstallerProcess $SetupPath @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', ('/LOG="{0}"' -f (Join-Path $TestRoot 'probe-install.log')))
        if (-not (Test-Path -LiteralPath (Join-Path $localData 'CineWind-Probe\probe.txt'))) { throw 'Installer bootstrap did not install its probe payload' }
        $probeUninstaller = Get-Uninstaller $false 'CineWindInstallerCIProbe'
        Invoke-InstallerProcess $probeUninstaller @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART')
        Write-Host 'PASS: standard-user process, installer initialization and authenticated network access'
        exit 0
    }
    Test-Installation 'local' 'standalone,vst3'
    Test-Installation 'local' 'standalone'
    Test-Installation 'local' 'vst3'
    Test-Installation 'network' 'standalone,vst3'
    $results | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $TestRoot 'user-results.json')
    exit 0
}

# This coordinator is intended for disposable, elevated Windows CI runners.
$SetupPath = (Resolve-Path -LiteralPath $SetupPath).Path
$repoRoot = Split-Path $PSScriptRoot -Parent
$releaseRoot = Join-Path $repoRoot 'Builds\VisualStudio2022\x64\Release'
$reportRoot = Split-Path $SetupPath -Parent
$suffix = [Guid]::NewGuid().ToString('N').Substring(0, 8)
$TestRoot = "C:\CineWind install checks à 測試 $suffix"
$testUser = "CineWind$suffix"
$shareName = "CineWind$suffix"
$userCreated = $false
$shareCreated = $false
$testProcess = $null

try {
    New-Item -ItemType Directory -Path $TestRoot | Out-Null
    & icacls.exe $TestRoot /grant '*S-1-5-32-545:(OI)(CI)M' | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Could not grant test-folder access to standard users' }
    Copy-Item -LiteralPath $SetupPath -Destination $TestRoot
    $SetupPath = Join-Path $TestRoot (Split-Path $SetupPath -Leaf)
    Copy-Item -LiteralPath $PSCommandPath -Destination (Join-Path $TestRoot 'check_windows_installer.ps1')
    Add-Type -OutputAssembly (Join-Path $TestRoot 'CineWindUserEnvironment.dll') -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Runtime.InteropServices;
public static class CineWindUserEnvironment {
    [DllImport("userenv.dll", SetLastError = true)]
    private static extern bool CreateEnvironmentBlock(out IntPtr block, IntPtr token, bool inherit);
    [DllImport("userenv.dll")]
    private static extern bool DestroyEnvironmentBlock(IntPtr block);
    public static void Apply(IntPtr token) {
        IntPtr block;
        if (!CreateEnvironmentBlock(out block, token, false))
            throw new Win32Exception(Marshal.GetLastWin32Error());
        try {
            var folders = new HashSet<string>(StringComparer.OrdinalIgnoreCase) {
                "TEMP", "TMP", "LOCALAPPDATA", "APPDATA", "USERPROFILE", "USERNAME", "USERDOMAIN"
            };
            for (IntPtr cursor = block; ; ) {
                string entry = Marshal.PtrToStringUni(cursor);
                if (String.IsNullOrEmpty(entry)) break;
                int separator = entry.IndexOf('=');
                if (separator > 0 && folders.Contains(entry.Substring(0, separator)))
                    Environment.SetEnvironmentVariable(entry.Substring(0, separator), entry.Substring(separator + 1));
                cursor = IntPtr.Add(cursor, (entry.Length + 1) * 2);
            }
        } finally { DestroyEnvironmentBlock(block); }
    }
}
'@
    if ($ProbeOnly) {
        $iscc = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
        $probeScript = Join-Path $TestRoot 'probe.iss'
        @"
[Setup]
AppId=CineWindInstallerCIProbe
AppName=CineWind install check
AppVersion=1.0.0
DefaultDirName={localappdata}\CineWind-Probe
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=$TestRoot
OutputBaseFilename=probe
[Files]
Source: "$SetupPath"; DestDir: "{app}"; DestName: "probe.txt"
"@ | Set-Content -Encoding utf8BOM $probeScript
        & $iscc $probeScript | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'Installer bootstrap probe compilation failed' }
        $SetupPath = Join-Path $TestRoot 'probe.exe'
    }
    if (-not $ProbeOnly) {
        @{
            app = (Get-FileHash -LiteralPath (Join-Path $releaseRoot 'Standalone Plugin\CineWind.exe')).Hash
            vst3 = (Get-FileHash -LiteralPath (Join-Path $releaseRoot 'VST3\CineWind.vst3\Contents\x86_64-win\CineWind.vst3')).Hash
        } | ConvertTo-Json | Set-Content (Join-Path $TestRoot 'expected.json')
    }

    $password = [Guid]::NewGuid().ToString('N') + 'aA!9'
    New-LocalUser -Name $testUser -Password (ConvertTo-SecureString $password -AsPlainText -Force) -AccountNeverExpires -PasswordNeverExpires | Out-Null
    $userCreated = $true
    Add-LocalGroupMember -Group (Get-LocalGroup -SID 'S-1-5-32-545') -Member $testUser
    Start-Service LanmanServer
    New-SmbShare -Name $shareName -Path $TestRoot -ReadAccess "$env:COMPUTERNAME\$testUser" | Out-Null
    $shareCreated = $true
    $NetworkSetup = "\\localhost\$shareName\$(Split-Path $SetupPath -Leaf)"

    @'
try {
    & "$PSScriptRoot\check_windows_installer.ps1" -Mode User -SetupPath $env:CINEWIND_TEST_SETUP -TestRoot $PSScriptRoot -NetworkSetup $env:CINEWIND_TEST_NETWORK_SETUP -ProbeOnly:$env:CINEWIND_TEST_PROBE *> "$PSScriptRoot\user-tests.log"
    exit $LASTEXITCODE
}
catch {
    $_ | Out-String | Add-Content "$PSScriptRoot\user-tests.log"
    exit 1
}
'@.Replace('$env:CINEWIND_TEST_NETWORK_SETUP', "'$NetworkSetup'").Replace('$env:CINEWIND_TEST_SETUP', "'$SetupPath'").Replace('$env:CINEWIND_TEST_PROBE', ('$' + $ProbeOnly.IsPresent.ToString().ToLowerInvariant())) | Set-Content (Join-Path $TestRoot 'run-user-tests.ps1')
    $shell = (Get-Process -Id $PID).Path
    $credential = [System.Management.Automation.PSCredential]::new("$env:COMPUTERNAME\$testUser", (ConvertTo-SecureString $password -AsPlainText -Force))
    Start-Service seclogon
    $testProcess = Start-Process -FilePath $shell -ArgumentList ('-NoProfile -ExecutionPolicy Bypass -File "{0}"' -f (Join-Path $TestRoot 'run-user-tests.ps1')) -Credential $credential -LoadUserProfile -WorkingDirectory $TestRoot -PassThru
    $timeout = if ($ProbeOnly) { 30000 } else { 240000 }
    if (-not $testProcess.WaitForExit($timeout)) { throw 'Standard-user tests timed out' }
    Get-Content (Join-Path $TestRoot 'user-tests.log') | Write-Host
    if ($testProcess.ExitCode -ne 0) { throw "Standard-user tests failed: $($testProcess.ExitCode)" }
    if ($ProbeOnly) { return }
    foreach ($result in (Get-Content (Join-Path $TestRoot 'user-results.json') -Raw | ConvertFrom-Json)) { $results.Add($result) }

    Test-Installation 'local' 'standalone,vst3' $true
    $results | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $reportRoot 'windows-install-checks.json')
    Write-Host 'PASS: standard-user and all-users installation, app startup, VST3 loading, network source, component selection and uninstall'
}
catch {
    Get-ChildItem -LiteralPath $TestRoot -Filter '*.log' -ErrorAction SilentlyContinue | ForEach-Object {
        Write-Host "Diagnostic log: $($_.Name)"
        Get-Content -LiteralPath $_.FullName -Tail 35 | Write-Host
    }
    throw
}
finally {
    if ($null -ne $testProcess) {
        if (-not $testProcess.HasExited) { $testProcess.Kill($true) }
        $testProcess.Dispose()
    }
    if ($shareCreated) { Remove-SmbShare -Name $shareName -Force }
    if ($userCreated) { Remove-LocalUser -Name $testUser }
    Get-ChildItem -LiteralPath $TestRoot -Filter '*.log' -ErrorAction SilentlyContinue | Copy-Item -Destination $reportRoot
    Remove-Item -LiteralPath $TestRoot -Recurse -Force -ErrorAction SilentlyContinue
}
