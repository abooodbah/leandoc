# Row tops in points. A pitch is available only between two row starts
# on the same physical page. A paragraph after the table is not a row.
#   powershell -File word-rows.ps1 -File a.docx -Table 2
param([Parameter(Mandatory)] [string]$File, [Parameter(Mandatory)] [int]$Table)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)

function Get-RowTop($Document, $Row) {
    $page = $null
    $top = $null
    foreach ($cell in $Row.Cells) {
        $start = $cell.Range.Start
        $point = $Document.Range($start, $start)
        $p = $point.Information(3) # wdActiveEndPageNumber
        $y = $point.Information(6) # wdVerticalPositionRelativeToPage
        $inCell = $point.Information(8) # wdVerticalPositionRelativeToTextBoundary
        # The text origin moves with vertical alignment. Subtract its
        # offset from the cell boundary before comparing adjacent rows.
        if ($p -lt 1 -or $y -lt 0 -or $inCell -lt 0 -or $inCell -gt $y) { continue }
        $boundary = $y - $inCell
        if ($null -eq $page -or $p -lt $page -or ($p -eq $page -and $boundary -lt $top)) {
            $page = $p
            $top = $boundary
        }
    }
    if ($null -ne $top) { [pscustomobject]@{ Page = $page; Top = $top } }
}

$word = New-Object -ComObject Word.Application
$doc = $null
$updateLinks = $null
try {
    $word.Visible = $false
    $word.DisplayAlerts = 0
    $word.AutomationSecurity = 3 # msoAutomationSecurityForceDisable
    $updateLinks = $word.Options.UpdateLinksAtOpen
    $word.Options.UpdateLinksAtOpen = $false
    $doc = $word.Documents.Open($File, $false, $true, $false)
    $word.ActiveWindow.View.Type = 3
    $word.ActiveWindow.View.ShowRevisionsAndComments = $false
    $doc.Repaginate()
    $t = $doc.Tables.Item($Table)
    $prev = $null
    foreach ($row in $t.Rows) {
        $current = Get-RowTop $doc $row
        $text = ($row.Range.Text -replace '[\x00-\x1f]', ' ' -replace '\s+', ' ').Trim()
        if ($text.Length -gt 30) { $text = $text.Substring(0, 30) }
        $h = 'n/a'
        $page = 'n/a'
        $y = 'n/a'
        if ($null -ne $current) {
            $page = $current.Page
            $y = [Math]::Round($current.Top, 2)
            if ($null -ne $prev -and $prev.Page -eq $page -and $current.Top -gt $prev.Top) {
                $h = [Math]::Round($current.Top - $prev.Top, 2)
            }
        }
        "{0}`tpage {1}`ttop {2}`tprev-row-height {3}`t{4}" -f $row.Index, $page, $y, $h, $text
        $prev = $current
    }
} finally {
    try {
        if ($null -ne $doc) { $doc.Close(0) }
    } finally {
        try {
            if ($null -ne $updateLinks) { $word.Options.UpdateLinksAtOpen = $updateLinks }
        } finally {
            $word.Quit()
        }
    }
}
