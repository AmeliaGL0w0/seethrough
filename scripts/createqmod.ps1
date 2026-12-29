Param(
    [String] $qmodName = "SeeThrough",
    [Switch] $help
)

if ($help) {
    Write-Output "createqmod [-qmodName name] packages the current build with QPM2."
    exit 0
}

& qpm2 qmod manifest --offline
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& qpm2 qmod zip --skip_build --offline
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($qmodName -and $qmodName -ne "SeeThrough") {
    Copy-Item -LiteralPath "SeeThrough.qmod" -Destination "$qmodName.qmod" -ErrorAction Stop
}
