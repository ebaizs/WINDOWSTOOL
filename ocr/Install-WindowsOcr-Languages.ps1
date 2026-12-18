$ErrorActionPreference = 'Continue'
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object Security.Principal.WindowsPrincipal($identity)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host 'Administrator permission is required. Requesting elevation...' -ForegroundColor Yellow
    $args = '-NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '"'
    Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList $args
    exit
}
$targets = @(
    @{ Tag = 'zh-CN'; Label = 'Simplified Chinese' },
    @{ Tag = 'zh-TW'; Label = 'Traditional Chinese (Taiwan)' },
    @{ Tag = 'en-US'; Label = 'English (United States)' }
)

Write-Host 'Windows native OCR language component setup' -ForegroundColor Cyan
Write-Host 'This script uses Windows Features on Demand; it does not install Tesseract.'
Write-Host ''

try {
    $allCapabilities = Get-WindowsCapability -Online
} catch {
    Write-Host ('Unable to query Windows capabilities: ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}

foreach ($target in $targets) {
    $tag = $target.Tag
    Write-Host ('[' + $target.Label + ' / ' + $tag + ']') -ForegroundColor Cyan

    $basic = $allCapabilities | Where-Object { $_.Name -like ('Language.Basic*' + $tag + '*') } | Select-Object -First 1
    if ($basic -and $basic.State -ne 'Installed') {
        Write-Host ('Installing basic language dependency: ' + $basic.Name)
        try {
            Add-WindowsCapability -Online -Name $basic.Name -ErrorAction Stop | Out-Null
        } catch {
            Write-Warning ('Basic language component could not be installed: ' + $_.Exception.Message)
        }
    }

    $ocr = $allCapabilities | Where-Object { $_.Name -like ('Language.OCR*' + $tag + '*') } | Select-Object -First 1
    if (-not $ocr) {
        Write-Warning ('This Windows image does not offer an OCR component for ' + $tag + '.')
        continue
    }
    if ($ocr.State -eq 'Installed') {
        Write-Host 'OCR component is already installed.' -ForegroundColor Green
        continue
    }

    Write-Host ('Installing OCR component: ' + $ocr.Name)
    try {
        Add-WindowsCapability -Online -Name $ocr.Name -ErrorAction Stop | Out-Null
        Write-Host 'Installed.' -ForegroundColor Green
    } catch {
        Write-Warning ('OCR component could not be installed: ' + $_.Exception.Message)
    }
}

Write-Host ''
Write-Host 'Finished. Restart WINDOWS助手 after the language components are installed.' -ForegroundColor Green
Write-Host 'If a language is not offered by this Windows edition, it cannot be installed by this script.'
