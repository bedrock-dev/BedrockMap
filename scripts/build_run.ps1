param(
    [switch]$Rel
)

& (Join-Path $PSScriptRoot 'build.ps1') -Rel:$Rel -Run
exit $LASTEXITCODE
