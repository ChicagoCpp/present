# Synthesizes src/app/demo/thunk.wav, the demo deck's "thunk" for impact
# lists: a low thump whose pitch drops fast (the body hitting), under a short
# filtered noise burst (the knock). Mono, 16-bit, 48 kHz, ~0.4 s.
#
# Made rather than downloaded so the demo has no third-party audio. Run it
# again after changing the numbers:  pwsh scripts/make_thunk.ps1
param([string]$Out = (Join-Path $PSScriptRoot "../src/app/demo/thunk.wav"))

$rate = 48000
$seconds = 0.4
$n = [int]($rate * $seconds)
$samples = New-Object double[] $n

$phase = 0.0
$noiseState = 0.0
$seed = [uint32]12345
for ($i = 0; $i -lt $n; $i++) {
    $t = $i / $rate
    # Body: a sine sweeping from ~155 Hz down to 45 Hz, dying away.
    $freq = 45 + 110 * [math]::Exp(-$t / 0.03)
    $phase += 2 * [math]::PI * $freq / $rate
    $attack = [math]::Min(1.0, $t / 0.002)
    $body = [math]::Sin($phase) * [math]::Exp(-$t / 0.09) * $attack
    # A little second harmonic, shorter, for a woody knock.
    $wood = 0.25 * [math]::Sin(2 * $phase) * [math]::Exp(-$t / 0.04) * $attack
    # Knock: low-passed noise, a few milliseconds long.
    $seed = [uint32](([uint64]$seed * 1664525 + 1013904223) % 4294967296)
    $white = ($seed / 4294967296.0) * 2 - 1
    $noiseState += 0.15 * ($white - $noiseState)
    $knock = 0.9 * $noiseState * [math]::Exp(-$t / 0.006)
    $samples[$i] = $body + $wood + $knock
}

# Normalize to 90% of full scale.
$peak = 0.0
foreach ($s in $samples) { $peak = [math]::Max($peak, [math]::Abs($s)) }
$gain = 0.9 / $peak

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
