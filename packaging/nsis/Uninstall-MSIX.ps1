param([string]$PackageName = 'Linuo.WindowsAssistant')
$ErrorActionPreference = 'Stop'
try {
    $packages = @(Get-AppxPackage -Name $PackageName -ErrorAction SilentlyContinue)
    foreach ($pkg in $packages) { Remove-AppxPackage -Package $pkg.PackageFullName -ErrorAction Stop }
    Write-Host '[OK] MSIX 已从当前用户卸载。'
    exit 0
}
catch { Write-Error $_; exit 1 }
