param(
    [Parameter(Mandatory)][string]$CurrentVersion,
    [Parameter(Mandatory)][string]$GameExe,
    [Parameter(Mandatory)][int]$GamePid,
    [switch]$Settings
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$repo = 'RoesMeister/sanctuary-unbound'
$root = $PSScriptRoot
$options = Join-Path $root 'include-test-updates'
$caption = 'Sanctuary Unbound'
$work = $null
$approved = $false
$lock = $null
$locked = $false
$keepRecovery = $false

function Read-Version([string]$tag) {
    if ($tag -notmatch '^v(\d{1,4})\.(\d{1,4})(?:\.(\d{1,4}))?(?:[-.](?:test|beta|rc)[.-]?(\d{1,4}))?$') { return }
    $build = if ($Matches[4]) { [int]$Matches[4] } else { 10000 }
    [version]::new([int]$Matches[1], [int]$Matches[2], [int]$Matches[3], $build)
}

function Show-UpdateMessage([string]$message, [string]$buttons = 'OK', [string]$heading = $caption) {
    Add-Type -AssemblyName System.Windows.Forms, System.Drawing
    $form = [Windows.Forms.Form]::new()
    $icon = $null
    $art = $null
    $bodyFont = [Drawing.Font]::new('Segoe UI', 11)
    $titleFont = [Drawing.Font]::new('Segoe UI Semibold', 19)
    try {
        $gold = [Drawing.Color]::FromArgb(225, 188, 118)
        $ink = [Drawing.Color]::FromArgb(18, 17, 20)
        $panel = [Drawing.Color]::FromArgb(32, 29, 33)
        $paper = [Drawing.Color]::FromArgb(235, 230, 219)
        $width = [Math]::Min(560, [Windows.Forms.Screen]::PrimaryScreen.WorkingArea.Width - 48)
        $form.Text = $caption
        $form.TopMost = $true
        $form.StartPosition = 'CenterScreen'
        $form.FormBorderStyle = 'None'
        $form.MaximizeBox = $false
        $form.MinimizeBox = $false
        $form.AutoScaleMode = 'Dpi'
        $form.BackColor = $gold
        $form.ForeColor = $paper
        $form.Font = $bodyFont

        $frame = [Windows.Forms.Panel]::new()
        $frame.BackColor = $ink
        $frame.Location = [Drawing.Point]::new(2, 2)
        $form.Controls.Add($frame)

        $header = [Windows.Forms.Panel]::new()
        $header.BackColor = $panel
        $header.SetBounds(0, 0, $width, 92)
        $frame.Controls.Add($header)
        try { $icon = [Drawing.Icon]::ExtractAssociatedIcon($exe) } catch {}
        if ($icon) {
            $form.Icon = $icon
            $art = $icon.ToBitmap()
            $badge = [Windows.Forms.PictureBox]::new()
            $badge.Image = $art
            $badge.SizeMode = 'Zoom'
            $badge.SetBounds(24, 21, 48, 48)
            $header.Controls.Add($badge)
        }
        $title = [Windows.Forms.Label]::new()
        $title.Text = $heading
        $title.Font = $titleFont
        $title.ForeColor = $gold
        $title.TextAlign = 'MiddleLeft'
        $title.SetBounds(90, 12, ($width - 142), 67)
        $header.Controls.Add($title)
        $close = [Windows.Forms.Button]::new()
        $close.Text = [string][char]0x00D7
        $close.AccessibleName = $labels[12]
        $close.DialogResult = 'Cancel'
        $close.FlatStyle = 'Flat'
        $close.FlatAppearance.BorderColor = $gold
        $close.BackColor = $ink
        $close.ForeColor = $gold
        $close.SetBounds(($width - 46), 15, 30, 30)
        $header.Controls.Add($close)
        $dragStart = {
            param($sender, $eventArgs)
            if ($eventArgs.Button -eq 'Left') {
                $window = $sender.FindForm()
                $window.Tag = $window.PointToClient([Windows.Forms.Cursor]::Position)
                $sender.Capture = $true
            }
        }
        $dragMove = {
            param($sender, $eventArgs)
            $window = $sender.FindForm()
            if ($sender.Capture -and $eventArgs.Button -eq 'Left' -and $window.Tag -is [Drawing.Point]) {
                $pointer = [Windows.Forms.Cursor]::Position
                $window.Location = [Drawing.Point]::new(($pointer.X - $window.Tag.X), ($pointer.Y - $window.Tag.Y))
            }
        }
        $dragEnd = {
            param($sender, $eventArgs)
            $sender.Capture = $false
            $sender.FindForm().Tag = $null
        }
        foreach ($surface in @($header, $title, $badge)) {
            if (!$surface) { continue }
            $surface.Add_MouseDown($dragStart)
            $surface.Add_MouseMove($dragMove)
            $surface.Add_MouseUp($dragEnd)
        }
        $rule = [Windows.Forms.Panel]::new()
        $rule.BackColor = $gold
        $rule.SetBounds(0, 90, $width, 2)
        $header.Controls.Add($rule)

        $text = [Windows.Forms.Label]::new()
        $text.AutoSize = $true
        $text.MaximumSize = [Drawing.Size]::new(($width - 48), 0)
        $text.Location = [Drawing.Point]::new(24, 113)
        $text.Text = $message
        $frame.Controls.Add($text)

        $actions = [Windows.Forms.FlowLayoutPanel]::new()
        $actions.FlowDirection = 'RightToLeft'
        $actions.WrapContents = $false
        $actions.SetBounds(24, ($text.Bottom + 18), ($width - 48), 48)
        $frame.Controls.Add($actions)
        $choices = switch ($buttons) {
            'YesNo' {
                @{ Text = $labels[7]; Result = 'Yes'; Primary = $true }
                @{ Text = $labels[8]; Result = 'No' }
            }
            'YesNoCancel' {
                @{ Text = $labels[10]; Result = 'Yes'; Primary = $true }
                @{ Text = $labels[11]; Result = 'No' }
                @{ Text = $labels[12]; Result = 'Cancel' }
            }
            default { @{ Text = $labels[9]; Result = 'OK'; Primary = $true } }
        }
        foreach ($choice in $choices) {
            $button = [Windows.Forms.Button]::new()
            $button.Text = $choice.Text
            $button.DialogResult = [Windows.Forms.DialogResult]$choice.Result
            $button.AutoSize = $true
            $button.MinimumSize = [Drawing.Size]::new(92, 40)
            $button.Padding = [Windows.Forms.Padding]::new(10, 0, 10, 0)
            $button.FlatStyle = 'Flat'
            $button.FlatAppearance.BorderColor = $gold
            $button.BackColor = if ($choice.Primary) { $gold } else { $panel }
            $button.ForeColor = if ($choice.Primary) { $ink } else { $paper }
            $actions.Controls.Add($button)
            if ($choice.Result -eq 'OK' -or ($buttons -eq 'YesNo' -and $choice.Result -eq 'No') -or
                $choice.Result -eq 'Cancel') {
                $form.CancelButton = $button
                $form.AcceptButton = $button
            }
        }
        $frame.Size = [Drawing.Size]::new($width, ($actions.Bottom + 18))
        $form.ClientSize = [Drawing.Size]::new(($frame.Width + 4), ($frame.Height + 4))
        [void]$form.CancelButton.Select()
        $form.ShowDialog()
    } finally {
        $form.Dispose()
        if ($art) { $art.Dispose() }
        if ($icon) { $icon.Dispose() }
        $titleFont.Dispose()
        $bodyFont.Dispose()
    }
}

try {
    if ([IO.Path]::GetFileName($GameExe) -ne $GameExe -or $GameExe -notlike '*.exe') { return }
    $exe = Join-Path $root $GameExe
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { return }
    $current = Read-Version $CurrentVersion
    if (!$current -and !$Settings) { return }
    $hasher = [Security.Cryptography.SHA256]::Create()
    try { $key = [BitConverter]::ToString($hasher.ComputeHash([Text.Encoding]::UTF8.GetBytes($root.ToUpperInvariant()))) }
    finally { $hasher.Dispose() }
    $lock = [Threading.Mutex]::new($false, "Local\D2PortUpdate-$key")
    try { $locked = $lock.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (!$locked) { return }

    $messages = Get-Content -LiteralPath (Join-Path $root 'UpdateMessages.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    $culture = [Globalization.CultureInfo]::CurrentUICulture
    $labels = $messages.($culture.Name)
    if (!$labels) { $labels = $messages.($culture.TwoLetterISOLanguageName) }
    if (!$labels) { $labels = $messages.en }
    if ($Settings) {
        $state = if (Test-Path -LiteralPath $options) { $labels[5] } else { $labels[6] }
        $answer = Show-UpdateMessage ($labels[0] -f $state) 'YesNoCancel'
        if ($answer -eq 'Yes') { [IO.File]::WriteAllText($options, 'yes') }
        if ($answer -eq 'No' -and (Test-Path -LiteralPath $options)) { [IO.File]::Delete($options) }
        return
    }

    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{ Accept = 'application/vnd.github+json'; 'User-Agent' = 'D2Port-Windows-Update' }
    # The repository ID stays the same across the Sanctuary Unbound rename.
    $releases = Invoke-RestMethod -Uri "https://api.github.com/repositories/1496024173/releases?per_page=30" -Headers $headers -TimeoutSec 6
    $includeTests = Test-Path -LiteralPath $options
    $candidate = foreach ($release in $releases) {
        $tag = $release.tag_name
        $version = Read-Version $tag
        if ($release.draft -or !$version -or $version -le $current -or
            (!$includeTests -and ($release.prerelease -or $version.Revision -lt 10000))) { continue }
        $asset = $release.assets | Where-Object {
            $_.name -ceq "Sanctuary-Unbound-$tag-Windows.zip" -and $_.state -eq 'uploaded' -and
            $_.size -gt 0 -and $_.size -le 128MB -and $_.digest -match '^sha256:[0-9a-f]{64}$' -and
            ($_.browser_download_url -ceq "https://github.com/$repo/releases/download/$tag/$($_.name)")
        } | Select-Object -First 1
        if ($asset) { [pscustomobject]@{ Version = $version; Tag = $tag; Asset = $asset } }
    }
    $next = $candidate | Sort-Object Version -Descending | Select-Object -First 1
    if (!$next) { return }
    $game = Get-Process -Id $GamePid -ErrorAction SilentlyContinue
    if (!$game -or $game.Path -ne $exe) { return }
    $heading = "$CurrentVersion $([char]0x2192) $($next.Tag)"
    if ((Show-UpdateMessage ($labels[1] -f $CurrentVersion, $next.Tag) 'YesNo' $heading) -ne 'Yes') { return }
    $approved = $true

    $work = Join-Path $root ('.update-' + [guid]::NewGuid().ToString('N'))
    [void][IO.Directory]::CreateDirectory($work)
    $zip = Join-Path $work 'release.zip'
    Invoke-WebRequest -UseBasicParsing -Uri $next.Asset.browser_download_url -OutFile $zip -TimeoutSec 90
    if ((Get-Item -LiteralPath $zip).Length -ne $next.Asset.size -or
        ('sha256:' + (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash) -ne $next.Asset.digest) {
        throw 'Release archive did not match GitHub metadata'
    }

    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    $files = [ordered]@{
        'SDL2.dll' = 'SDL2.dll'
        'UpdateMessages.json' = 'UpdateMessages.json'
        'Update.ps1' = 'Update.ps1'
        'Sanctuary Unbound.exe' = $GameExe
    }
    try {
        foreach ($file in $files.Keys) {
            $entries = @($archive.Entries | Where-Object { $_.FullName -ceq $file -or $_.FullName -ceq "./$file" })
            if ($entries.Count -ne 1 -or $entries[0].Length -le 0 -or $entries[0].Length -gt 64MB) {
                throw "Missing or invalid package file: $file"
            }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entries[0], (Join-Path $work $file))
        }
    } finally { $archive.Dispose() }

    if (!$game.HasExited) { [void](Show-UpdateMessage $labels[2]) }
    $game.WaitForExit()
    $changed = [Collections.Generic.List[string]]::new()
    try {
        foreach ($file in $files.Keys) {
            $target = Join-Path $root $files[$file]
            $incoming = Join-Path $work $file
            if (Test-Path -LiteralPath $target) {
                [IO.File]::Replace($incoming, $target, "$incoming.previous")
            } else {
                [IO.File]::Move($incoming, $target)
            }
            $changed.Add($file)
        }
    } catch {
        $keepRecovery = $true
        for ($i = $changed.Count - 1; $i -ge 0; $i--) {
            $file = $changed[$i]
            $target = Join-Path $root $files[$file]
            $previous = Join-Path $work "$file.previous"
            if ([IO.File]::Exists($previous)) {
                [IO.File]::Replace($previous, $target, (Join-Path $work "$file.failed"))
            } else { [IO.File]::Delete($target) }
        }
        $keepRecovery = $false
        throw
    }
    [void](Show-UpdateMessage ($labels[3] -f $next.Tag))
} catch {
    if (($approved -or $Settings) -and $labels) { [void](Show-UpdateMessage $labels[4]) }
} finally {
    if ($work -and [IO.Directory]::Exists($work)) {
        # A failed rollback can leave the recovery files here.
        if (!$keepRecovery) {
            Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
    if ($locked) { $lock.ReleaseMutex() }
    if ($lock) { $lock.Dispose() }
}
