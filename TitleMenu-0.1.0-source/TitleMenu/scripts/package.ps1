param([ValidateSet('Release')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$releaseName = 'TitleMenu-0.1.0-win64'
$dist = Join-Path $projectRoot ('dist\' + $releaseName)
New-Item -ItemType Directory -Force -Path $dist | Out-Null
foreach ($name in @('TitleAttach.exe','TitleMenu.asi','TitleHook.dll')) {
    $source = Join-Path $projectRoot "build\$Configuration\$name"
    $target = Join-Path $dist $name
    if ((Test-Path -LiteralPath $target) -and
        (Get-FileHash -LiteralPath $source).Hash -eq (Get-FileHash -LiteralPath $target).Hash) { continue }
    Copy-Item -LiteralPath $source -Destination $target -Force
}
foreach ($name in @('Attach.cmd','README.md','LICENSE','THIRD_PARTY_NOTICES.md','VALIDATION.md')) {
    Copy-Item -LiteralPath (Join-Path $projectRoot $name) -Destination $dist -Force
}
if (-not (Test-Path -LiteralPath (Join-Path $dist 'TitleMenu.ini'))) {
    Copy-Item -LiteralPath (Join-Path $projectRoot 'TitleMenu.ini') -Destination $dist
}
$licenses = Join-Path $dist 'licenses'
New-Item -ItemType Directory -Force -Path $licenses | Out-Null
Copy-Item -LiteralPath (Join-Path $projectRoot 'third_party\titlehook\LICENSE.txt') -Destination (Join-Path $licenses 'Runtime-MIT.txt') -Force
Copy-Item -LiteralPath (Join-Path $projectRoot 'third_party\titlehook\LICENSE-NativeDB.txt') -Destination (Join-Path $licenses 'NativeDB-CC-BY-4.0.txt') -Force
Copy-Item -LiteralPath (Join-Path $projectRoot 'third_party\minhook\LICENSE.txt') -Destination (Join-Path $licenses 'MinHook-BSD.txt') -Force
$runtimeFiles = @(Get-ChildItem -LiteralPath $dist -File -Recurse | Where-Object { $_.Extension -notin @('.log','.run') -and $_.Name -ne 'SHA256SUMS.txt' })
$checksums = foreach ($file in $runtimeFiles) {
    $relative = $file.FullName.Substring($dist.Length + 1).Replace('\','/')
    '{0}  {1}' -f (Get-FileHash -LiteralPath $file.FullName).Hash.ToLowerInvariant(),$relative
}
[IO.File]::WriteAllLines((Join-Path $dist 'SHA256SUMS.txt'), [string[]]$checksums)
$runtimeFiles += Get-Item -LiteralPath (Join-Path $dist 'SHA256SUMS.txt')
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
function Write-ReleaseZip([string]$Archive, [string]$Root, [string]$Prefix, $Files) {
    $stream = [IO.File]::Open($Archive, [IO.FileMode]::Create)
    $zip = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in $Files) {
            $relative = $file.FullName.Substring($Root.Length + 1).Replace('\','/')
            $entry = $zip.CreateEntry($Prefix+'/'+$relative)
            $entry.LastWriteTime = [DateTimeOffset]::new(2000,1,1,0,0,0,[TimeSpan]::Zero)
            $entry.ExternalAttributes = 0
            $inputStream = [IO.File]::OpenRead($file.FullName)
            $outputStream = $entry.Open()
            try { $inputStream.CopyTo($outputStream) }
            finally { $outputStream.Dispose(); $inputStream.Dispose() }
        }
    } finally { $zip.Dispose(); $stream.Dispose() }
}
Write-ReleaseZip (Join-Path $projectRoot ('dist\'+$releaseName+'.zip')) $dist $releaseName $runtimeFiles
$sourceFiles = foreach ($name in @('src','tests','scripts','third_party','.github')) {
    Get-ChildItem -LiteralPath (Join-Path $projectRoot $name) -File -Recurse -Force
}
foreach ($name in @('CMakeLists.txt','Attach.cmd','TitleMenu.ini','README.md','LICENSE','THIRD_PARTY_NOTICES.md','VALIDATION.md','CONTRIBUTING.md','.gitignore','.gitattributes')) {
    $sourceFiles += Get-Item -LiteralPath (Join-Path $projectRoot $name) -Force
}
Write-ReleaseZip (Join-Path $projectRoot 'dist\TitleMenu-0.1.0-source.zip') $projectRoot 'TitleMenu' $sourceFiles
Write-Output 'Created runtime and GitHub-ready source ZIPs in dist.'
