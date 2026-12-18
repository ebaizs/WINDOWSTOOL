param(
    [Parameter(Mandatory=$true)][string]$PackagePath,
    [Parameter(Mandatory=$true)][string]$CertificatePath
)
$ErrorActionPreference = 'Stop'
try {
    if (-not (Test-Path -LiteralPath $PackagePath)) { throw "找不到 MSIX：$PackagePath" }
    if (-not (Test-Path -LiteralPath $CertificatePath)) { throw "找不到签名证书：$CertificatePath" }

    $sig = Get-AuthenticodeSignature -FilePath $PackagePath
    if (-not $sig.SignerCertificate) { throw 'MSIX 没有有效的签名证书。' }
    $cer = [System.Security.Cryptography.X509Certificates.X509Certificate2]::new($CertificatePath)
    if ($sig.SignerCertificate.Thumbprint -ne $cer.Thumbprint) { throw '安装包签名与随附证书不匹配，已中止安装。' }
    if ($sig.SignerCertificate.Subject -ne 'CN=Linuo') { throw "签名发布者不匹配：$($sig.SignerCertificate.Subject)" }

    $existing = Get-ChildItem Cert:\LocalMachine\TrustedPeople | Where-Object Thumbprint -eq $cer.Thumbprint
    if (-not $existing) {
        Import-Certificate -FilePath $CertificatePath -CertStoreLocation 'Cert:\LocalMachine\TrustedPeople' | Out-Null
    }

    # Add-AppxPackage registers the package for the installing user, preserving Package Identity.
    Add-AppxPackage -Path $PackagePath -ForceUpdateFromAnyVersion -ErrorAction Stop
    $pkg = Get-AppxPackage -Name 'Linuo.WindowsAssistant' | Where-Object { $_.Status -eq 'Ok' } | Select-Object -First 1
    if (-not $pkg) { throw 'MSIX 命令执行完成，但未检测到已注册的 WINDOWS助手 程序包。' }
    Write-Host '[OK] WINDOWS助手 MSIX 安装成功。'
    exit 0
}
catch {
    Write-Error $_
    exit 1
}
