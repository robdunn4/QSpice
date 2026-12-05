# MakeHelpSearch.ps1 -- writes search.js for the QSchView help.
#
# Run from the help's build step, or by hand after editing the pages:
#   powershell -NoProfile -ExecutionPolicy Bypass -File MakeHelpSearch.ps1 [HelpFolder]
# HelpFolder defaults to the QSchView_Help folder beside this script.
#
# search.js holds every topic's title and text, so the search page can
# search the pages: a page opened from disk may not read other files.
# keywords.html and search.html are left out.
param([string]$HelpFolder = (Join-Path $PSScriptRoot 'QSchView_Help'))

$ErrorActionPreference = 'Stop'

$pages = @()
Get-ChildItem -Path $HelpFolder -Filter '*.html' |
  Where-Object { $_.Name -notin @('keywords.html', 'search.html') } |
  Sort-Object Name |
  ForEach-Object {
    $html = [System.IO.File]::ReadAllText($_.FullName, [System.Text.Encoding]::UTF8)

    $title = ''
    if ($html -match '(?s)<title>(.*?)</title>') {
      $title = [System.Net.WebUtility]::HtmlDecode($Matches[1]) -replace ' - QSchView Help$', ''
    }

    # The topic only: what is inside <main id="topic">.
    $body = $html
    if ($html -match '(?s)<main id="topic">(.*)</main>') { $body = $Matches[1] }
    $text = $body -replace '(?s)<[^>]*>', ' '
    $text = [System.Net.WebUtility]::HtmlDecode($text)
    $text = ($text -replace '\s+', ' ').Trim()

    $pages += [ordered]@{ file = $_.Name; title = $title; text = $text }
  }

$json = ConvertTo-Json -InputObject $pages -Depth 3
$out = "// Made by MakeHelpSearch.ps1 from the help pages; do not edit.`n" +
       "const HELP_PAGES = $json;`n"
[System.IO.File]::WriteAllText((Join-Path $HelpFolder 'search.js'), $out,
                               (New-Object System.Text.UTF8Encoding($false)))
Write-Host "search.js: $($pages.Count) pages"
