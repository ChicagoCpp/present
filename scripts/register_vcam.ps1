<#
.SYNOPSIS
    Installs or removes present's virtual camera (Windows 11). Run as administrator.

.DESCRIPTION
    Windows' Frame Server service hosts virtual cameras. It runs as LOCAL
    SERVICE, so it can't load the camera DLL from your build tree (inside your
    user profile). This script copies present_vcam.dll to
    %ProgramFiles%\present and registers it as a COM server.

    Run it once, and again whenever src/vcam changes. present itself creates
    and removes the camera (Show > Send Video to Virtual Camera); this only
    makes it possible.

.PARAMETER Dll
    The present_vcam.dll to install. Default: the newest one under build\*\bin.

.PARAMETER Unregister
    Remove the camera instead.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\register_vcam.ps1
#>
#Requires -RunAsAdministrator
param(
    [string]$Dll,
    [switch]$Unregister
)
$ErrorActionPreference = 'Stop'

$target = Join-Path $env:ProgramFiles 'present\present_vcam.dll'

function Invoke-Regsvr32([string[]]$Arguments) {
    $process = Start-Process regsvr32.exe -ArgumentList $Arguments -Wait -PassThru
    if ($process.ExitCode -ne 0) {
        throw "regsvr32 $($Arguments -join ' ') failed (exit code $($process.ExitCode))"
    }
}

# Frame Server keeps the DLL loaded while a camera is in use: stop it so the
# file can be replaced. Windows starts it again when an app opens a camera.
foreach ($service in 'FrameServerMonitor', 'FrameServer') {
    if (Get-Service $service -ErrorAction SilentlyContinue) {
        Stop-Service $service -Force
    }
}

if ($Unregister) {
    if (Test-Path $target) {
        Invoke-Regsvr32 @('/s', '/u', "`"$target`"")
        Remove-Item $target
        Remove-Item (Split-Path $target) -ErrorAction SilentlyContinue # only if empty
    }
    Write-Host 'present virtual camera removed.'
    return
}

if (-not $Dll) {
    $repo = Split-Path $PSScriptRoot
    $found = Get-ChildItem (Join-Path $repo 'build\*\bin\present_vcam.dll') -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $found) {
        throw 'No build\*\bin\present_vcam.dll found. Build present first, or pass -Dll.'
    }
    $Dll = $found.FullName
}

New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
Copy-Item $Dll $target -Force
Invoke-Regsvr32 @('/s', "`"$target`"")
Write-Host "Installed $Dll"
Write-Host "       as $target"
Write-Host 'In present: Show > Send Video to Virtual Camera.'
