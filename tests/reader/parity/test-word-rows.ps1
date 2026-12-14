# Run without Word. The first cell is centered and starts well below its row.
$ErrorActionPreference = 'Stop'
$positions = @(
    @(139, 283.3, 75.7), @(139, 207.6, 0),
    @(139, 442.3, 0), @(139, 457.3, 0),
    @(140, 155.2, 0), @(140, -1, -1)
)
$rows = foreach ($n in 0, 2, 3, 4, 5) {
    $range = @{ Start = $n; Text = "row $n" }
    $cells = @(@{ Range = $range })
    if ($n -eq 0) { $cells += @{ Range = @{ Start = 1 } } }
    @{ Index = $n; Range = $range; Cells = $cells }
}
$tableStub = @{ Rows = $rows; Range = @{ End = 5 } }
$tables = [pscustomobject]@{}
$tables | Add-Member ScriptMethod Item { $tableStub }
$document = [pscustomobject]@{ Tables = $tables }
$document | Add-Member ScriptMethod Range {
    $point = [pscustomobject]@{ Position = $positions[$args[0]] }
    $point | Add-Member ScriptMethod Information {
        switch ($args[0]) {
            3 { $this.Position[0] }
            6 { $this.Position[1] }
            8 { $this.Position[2] }
            default { throw "Unexpected Word property" }
        }
    }
    $point
}
$document | Add-Member ScriptMethod Repaginate {}
$document | Add-Member ScriptMethod Close {}
$documents = [pscustomobject]@{}
$documents | Add-Member ScriptMethod Open { $document }
$app = [pscustomobject]@{
    Documents = $documents
    ActiveWindow = @{ View = @{} }
    Options = @{ UpdateLinksAtOpen = $true }
    AutomationSecurity = 0
    QuitCount = 0
    Visible = $false
    DisplayAlerts = 0
}
$app | Add-Member ScriptMethod Quit {
    if ($args.Count -ne 0) { throw 'Windows PowerShell 5.1 requires Word.Quit() with no arguments' }
    $this.QuitCount++
}
function New-Object([string]$ComObject) {
    if ($ComObject -ne 'Word.Application') { throw "Unexpected COM object" }
    $app
}
$result = & "$PSScriptRoot/word-rows.ps1" -File 'example.docx' -Table 1
if ($app.QuitCount -ne 1) { throw 'Expected Word to quit exactly once' }
if ($result[0] -notmatch 'top 207[.,]6' -or $result[1] -notmatch 'prev-row-height 234[.,]7' -or
    $result[2] -notmatch 'prev-row-height 15\b' -or $result[3] -notmatch 'prev-row-height n/a' -or
    $result[4] -notmatch 'top n/a' -or $result -match 'last-row-height -?\d') {
    throw "Incorrect row measurements: $($result -join ' / ')"
}
