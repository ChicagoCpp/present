# Synthesizes src/app/demo/swoosh.wav, the demo deck's "swoosh" for the
# curtain opening (a Split transition): noise through a band-pass filter
# whose loudness and pitch follow how fast the curtain halves move. The
# transition eases in and out (InOutCubic), so the swoosh swells to the
# middle and dies away with it. Mono, 16-bit, 48 kHz.
#
# Made rather than downloaded so the demo has no third-party audio. Run it
# again after changing the numbers (e.g. -Seconds to match the transition's
# durationMs):  pwsh scripts/make_swoosh.ps1
param(
    [string]$Out = (Join-Path $PSScriptRoot "../src/app/demo/swoosh.wav"),
    [double]$Seconds = 2.2
)

$rate = 48000
$tail = 0.15 # a little longer than the movement, to ring out
$n = [int]($rate * ($Seconds + $tail))
$samples = New-Object double[] $n

# The curtain's speed at progress p, from InOutCubic's slope, scaled to 0..1
# (it's 3 at the middle).
function Speed([double]$p) {
    if ($p -le 0 -or $p -ge 1) { return 0.0 }
    if ($p -lt 0.5) { return 12 * $p * $p / 3 }
    $q = 2 - 2 * $p
    return 3 * $q * $q / 3
}

# Two state-variable band-pass filters (Chamberlin), one a little higher:
# fabric rushing past has a broad, breathy sound.
$low1 = 0.0; $band1 = 0.0
$low2 = 0.0; $band2 = 0.0
$q = 0.9 # damping: lower rings more
$seed = [uint32]4242
for ($i = 0; $i -lt $n; $i++) {
    $t = $i / $rate
    $speed = Speed ($t / $Seconds)
    # After the movement stops, fade what's left over the tail.
    if ($t -gt $Seconds) { $speed = 0.0 }

    $seed = [uint32](([uint64]$seed * 1664525 + 1013904223) % 4294967296)
    $white = ($seed / 4294967296.0) * 2 - 1

    # Pitch rises with speed: 250 Hz at rest to ~2.2 kHz at the fastest.
    $centre = 250 + 1950 * $speed
    $f1 = 2 * [math]::Sin([math]::PI * $centre / $rate)
    $f2 = 2 * [math]::Sin([math]::PI * ($centre * 1.6) / $rate)

    $high1 = $white - $low1 - $q * $band1
    $band1 += $f1 * $high1
    $low1 += $f1 * $band1

    $high2 = $white - $low2 - $q * $band2
    $band2 += $f2 * $high2
    $low2 += $f2 * $band2

    # Loudness follows speed, so it swells into the middle and away again.
    $loud = $speed
    $samples[$i] = $loud * ($band1 + 0.5 * $band2)
}

# A short fade at both ends so it never clicks.
$edge = [int]($rate * 0.01)
for ($i = 0; $i -lt $edge; $i++) {
    $g = $i / $edge
    $samples[$i] *= $g
    $samples[$n - 1 - $i] *= $g
}

# Normalize to 85% of full scale.
$peak = 0.0
foreach ($s in $samples) { $peak = [math]::Max($peak, [math]::Abs($s)) }
$gain = 0.85 / $peak

$stream = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter $stream
$dataBytes = $n * 2
$w.Write([Text.Encoding]::ASCII.GetBytes("RIFF")); $w.Write([int](36 + $dataBytes))
$w.Write([Text.Encoding]::ASCII.GetBytes("WAVEfmt ")); $w.Write([int]16)
$w.Write([int16]1)          # PCM
$w.Write([int16]1)          # mono
$w.Write([int]$rate)
$w.Write([int]($rate * 2))  # bytes per second
$w.Write([int16]2)          # bytes per frame
$w.Write([int16]16)         # bits per sample
$w.Write([Text.Encoding]::ASCII.GetBytes("data")); $w.Write([int]$dataBytes)
foreach ($s in $samples) { $w.Write([int16][math]::Round($s * $gain * 32767)) }
$w.Flush()
[IO.File]::WriteAllBytes([IO.Path]::GetFullPath($Out), $stream.ToArray())
"Wrote $([IO.Path]::GetFullPath($Out)) ($($stream.Length) bytes)"
