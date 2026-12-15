# Load the x64 Visual Studio build environment into the current PowerShell session.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
    throw 'Could not find vswhere.exe. Install Visual Studio or Visual Studio Build Tools.'
}

$installation = & $vswhere -latest -products '*' -requires `
    Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath
if ($LASTEXITCODE -ne 0 -or -not $installation) {
    throw 'Could not find a Visual Studio installation with MSVC x64 and C++ CMake tools.'
}

$launcher = Join-Path $installation 'Common7\Tools\Launch-VsDevShell.ps1'
& $launcher -Arch amd64 -HostArch amd64 -SkipAutomaticLocation

Get-Command -Name cl.exe, cmake.exe -CommandType Application -ErrorAction Stop | Out-Null
