param([switch]$SkipInstall)
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$packageRoot = Join-Path $projectRoot 'dist\msix'
$distRoot = Join-Path $projectRoot 'dist'
$manifestSource = Join-Path $PSScriptRoot 'AppxManifest.xml'
$assetsSource = Join-Path $PSScriptRoot 'Assets'
$publisher = 'CN=Linuo'

function Write-Step([string]$Message) {
    Write-Host ('[MSIX] ' + $Message) -ForegroundColor Cyan
}

Write-Step 'Checking build outputs...'
$appExe = Join-Path $projectRoot 'app.exe'
$bridgeDll = Join-Path $projectRoot 'build\ocr\LinuoOcrBridge.dll'
if (-not (Test-Path -LiteralPath $appExe)) { throw 'app.exe was not found. Run build_manual.bat first.' }
if (-not (Test-Path -LiteralPath $bridgeDll)) { throw 'LinuoOcrBridge.dll was not found. Run bridge\msvc\Build-OCRBridge.bat first.' }
if (-not (Test-Path -LiteralPath $manifestSource)) { throw 'MSIX AppxManifest.xml was not found.' }
if (-not (Test-Path -LiteralPath $assetsSource)) { throw 'MSIX Assets folder was not found.' }

Write-Step 'Preparing package directory...'
if (Test-Path -LiteralPath $packageRoot) { Remove-Item -LiteralPath $packageRoot -Recurse -Force }
New-Item -ItemType Directory -Path $packageRoot -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $packageRoot 'Assets') -Force | Out-Null
Copy-Item -LiteralPath $appExe -Destination (Join-Path $packageRoot 'app.exe') -Force
Copy-Item -LiteralPath $bridgeDll -Destination (Join-Path $packageRoot 'LinuoOcrBridge.dll') -Force
Copy-Item -LiteralPath $manifestSource -Destination (Join-Path $packageRoot 'AppxManifest.xml') -Force
Copy-Item -Path (Join-Path $assetsSource '*') -Destination (Join-Path $packageRoot 'Assets') -Force

Write-Step 'Locating Windows SDK packaging tools...'
$sdkRoot = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
if (-not (Test-Path -LiteralPath $sdkRoot)) { throw 'Windows 10/11 SDK was not found. Install the Windows SDK component in Visual Studio Installer.' }
$sdkToolDir = $null
$versions = Get-ChildItem -LiteralPath $sdkRoot -Directory | Sort-Object { try { [version]$_.Name } catch { [version]'0.0' } } -Descending
foreach ($versionDir in $versions) {
    $candidate = Join-Path $versionDir.FullName 'x64'
    if ((Test-Path (Join-Path $candidate 'makeappx.exe')) -and (Test-Path (Join-Path $candidate 'signtool.exe'))) {
        $sdkToolDir = $candidate
        break
    }
}
if (-not $sdkToolDir) { throw 'makeappx.exe or signtool.exe was not found in the Windows SDK.' }
$makeAppx = Join-Path $sdkToolDir 'makeappx.exe'
$signTool = Join-Path $sdkToolDir 'signtool.exe'

$msixPath = Join-Path $distRoot 'WINDOWS助手_V2.1.2_MSIX.msix'
if (-not (Test-Path -LiteralPath $distRoot)) { New-Item -ItemType Directory -Path $distRoot -Force | Out-Null }
if (Test-Path -LiteralPath $msixPath) { Remove-Item -LiteralPath $msixPath -Force }

Write-Step 'Packing MSIX...'
& $makeAppx pack /d $packageRoot /p $msixPath /o
if ($LASTEXITCODE -ne 0) { throw "MakeAppx failed with exit code $LASTEXITCODE." }

# A signing certificate is needed to sign the MSIX, but the CI runner does not
# need to trust that certificate. Trust is established on the end user's PC by
# Install-MSIX.ps1 immediately before Add-AppxPackage is called.
Write-Step 'Loading or creating the MSIX signing certificate...'
if ($env:MSIX_PFX_PATH -and (Test-Path -LiteralPath $env:MSIX_PFX_PATH)) {
    if (-not $env:MSIX_PFX_PASSWORD) { throw 'MSIX_PFX_PASSWORD is missing.' }
    $pfxPassword = ConvertTo-SecureString $env:MSIX_PFX_PASSWORD -AsPlainText -Force
    Import-PfxCertificate -FilePath $env:MSIX_PFX_PATH -CertStoreLocation 'Cert:\CurrentUser\My' -Password $pfxPassword | Out-Null
}
$cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object {
    $_.Subject -eq $publisher -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date).AddDays(1)
} | Sort-Object NotAfter -Descending | Select-Object -First 1
if (-not $cert) {
    $cert = New-SelfSignedCertificate -Type Custom -Subject $publisher `
        -KeyUsage DigitalSignature -FriendlyName 'WINDOWS助手 MSIX Development Signing' `
        -CertStoreLocation 'Cert:\CurrentUser\My' -HashAlgorithm SHA256 -KeyLength 2048 `
        -NotAfter (Get-Date).AddYears(5) `
        -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3')
}

Write-Step 'Exporting the public signing certificate...'
$cerPath = Join-Path $distRoot 'WINDOWS助手_MSIX_开发证书.cer'
Export-Certificate -Cert $cert -FilePath $cerPath -Force | Out-Null

# Do NOT run certutil here. Importing a temporary certificate into Root and
# TrustedPeople is unnecessary for signing and can stall the hosted CI runner.
Write-Step 'Signing MSIX (no certificate-store import on the build machine)...'
& $signTool sign /fd SHA256 /sha1 $cert.Thumbprint /s My /v $msixPath
if ($LASTEXITCODE -ne 0) { throw "SignTool failed with exit code $LASTEXITCODE." }

# Read the embedded signer without requiring the self-signed certificate to be
# trusted on the CI runner. A trust-chain warning is expected for this CI-only
# self-signed certificate; a missing signer or hash mismatch is not acceptable.
Write-Step 'Checking the embedded MSIX signature...'
$signature = Get-AuthenticodeSignature -FilePath $msixPath
if (-not $signature.SignerCertificate) {
    throw 'MSIX signature was not found after signing.'
}
if ($signature.SignerCertificate.Thumbprint -ne $cert.Thumbprint) {
    throw 'The embedded MSIX signing certificate does not match the certificate used for signing.'
}
if ($signature.Status.ToString() -in @('NotSigned', 'HashMismatch')) {
    throw "MSIX signature check failed: $($signature.Status) - $($signature.StatusMessage)"
}
if ($signature.Status.ToString() -eq 'NotTrusted') {
    Write-Step 'Signature and signer detected. Self-signed trust is intentionally deferred to the target PC.'
} elseif ($signature.Status.ToString() -eq 'Valid') {
    Write-Step 'MSIX signature is valid.'
} else {
    Write-Warning ("Signer certificate matched, but Windows reported status '{0}': {1}" -f $signature.Status, $signature.StatusMessage)
}

if ($SkipInstall) {
    Write-Step 'SkipInstall is enabled; package was not installed on the build machine.'
} else {
    Write-Step 'Installing the signed MSIX for the current user...'
    try {
        # For local builds, establish trust only when installation is requested.
        $trusted = Get-ChildItem Cert:\CurrentUser\TrustedPeople | Where-Object Thumbprint -eq $cert.Thumbprint | Select-Object -First 1
        if (-not $trusted) {
            Import-Certificate -FilePath $cerPath -CertStoreLocation 'Cert:\CurrentUser\TrustedPeople' | Out-Null
        }
        Add-AppxPackage -Path $msixPath -ForceUpdateFromAnyVersion -ErrorAction Stop
        Write-Host '[OK] MSIX installed. Launch WINDOWS助手 from the Windows Start menu.' -ForegroundColor Green
    } catch {
        Write-Warning ('The MSIX was built and signed, but Windows did not install it automatically: ' + $_.Exception.Message)
        Write-Host ('Install manually with: Add-AppxPackage -Path "' + $msixPath + '"') -ForegroundColor Yellow
        Write-Host 'If Windows blocks sideloading, enable Developer Mode or app sideloading and retry.' -ForegroundColor Yellow
    }
}

Write-Host ''
Write-Host ('MSIX: ' + $msixPath) -ForegroundColor Green
Write-Host ('Certificate: ' + $cerPath) -ForegroundColor Green
