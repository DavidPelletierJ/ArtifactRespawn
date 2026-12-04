param([int]$Size, [string]$Out)
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap $Size, $Size
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'AntiAlias'
$s = $Size / 512.0
function New-Pt([double]$x, [double]$y) { New-Object System.Drawing.PointF ([float]($x * $s)), ([float]($y * $s)) }
function New-Col($a, $r, $gr, $b) { [System.Drawing.Color]::FromArgb($a, $r, $gr, $b) }

# Background
$bgRect = New-Object System.Drawing.Rectangle 0, 0, $Size, $Size
$bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush $bgRect, (New-Col 255 22 10 24), (New-Col 255 52 14 30), 45
$g.FillRectangle($bg, $bgRect)

function Fill-Glow($cx, $cy, $r, $color, $alpha) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddEllipse([float](($cx - $r) * $s), [float](($cy - $r) * $s), [float](2 * $r * $s), [float](2 * $r * $s))
    $pgb = New-Object System.Drawing.Drawing2D.PathGradientBrush $path
    $pgb.CenterColor = New-Col $alpha $color.R $color.G $color.B
    $pgb.SurroundColors = @((New-Col 0 $color.R $color.G $color.B))
    $g.FillPath($pgb, $path)
}

# ---------- Somersloop: big ridged red spiral shell ----------
$cx = 268; $cy = 238
$k = 0.17
$turns = 2.75
$thetaMax = $turns * 2 * [Math]::PI
$rMax = 190
$a = $rMax / [Math]::Exp($k * $thetaMax)
$rot = -0.2
function Get-SpiralPt([double]$theta) {
    $r = $a * [Math]::Exp($k * $theta)
    New-Pt ($cx + $r * [Math]::Cos($theta + $rot)) ($cy + $r * [Math]::Sin($theta + $rot))
}

Fill-Glow $cx $cy 230 (New-Col 255 255 70 40) 120

# Dark body silhouette (whole spiral filled)
$outline = New-Object System.Collections.Generic.List[System.Drawing.PointF]
for ($t = 0.0; $t -le $thetaMax; $t += 0.05) { $outline.Add((Get-SpiralPt $t)) }
$body = New-Object System.Drawing.Drawing2D.GraphicsPath
$body.AddPolygon($outline.ToArray())
$g.FillPath((New-Object System.Drawing.SolidBrush (New-Col 255 70 8 18)), $body)

# Chambers between one turn and the next, outermost last so they sit on top
$step = [Math]::PI / 7
$start = 2 * [Math]::PI
$septaPen = New-Object System.Drawing.Pen (New-Col 255 60 5 15), ([float](4 * $s))
$spikeBrush = New-Object System.Drawing.SolidBrush (New-Col 255 120 10 25)
$i = 0
for ($t0 = $start; $t0 -lt $thetaMax - 0.001; $t0 += $step) {
    $t1 = [Math]::Min($t0 + $step, $thetaMax)
    $pts = New-Object System.Collections.Generic.List[System.Drawing.PointF]
    for ($t = $t0; $t -le $t1 + 0.0001; $t += $step / 6) { $pts.Add((Get-SpiralPt $t)) }
    for ($t = $t1; $t -ge $t0 - 0.0001; $t -= $step / 6) { $pts.Add((Get-SpiralPt ($t - 2 * [Math]::PI))) }
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddPolygon($pts.ToArray())

    # Colour: brighter and more orange toward the open end of the shell
    $f = ($t0 - $start) / ($thetaMax - $start)
    $inner = Get-SpiralPt (($t0 + $t1) / 2 - 2 * [Math]::PI)
    $outer = Get-SpiralPt (($t0 + $t1) / 2)
    if ([Math]::Abs($inner.X - $outer.X) + [Math]::Abs($inner.Y - $outer.Y) -lt 1) { $outer = New-Object System.Drawing.PointF ($inner.X + 1), $inner.Y }
    $cIn = New-Col 255 ([int](255)) ([int](150 + 60 * $f)) ([int](60 + 30 * $f))
    $cOut = New-Col 255 ([int](150 + 60 * $f)) ([int](15 + 20 * $f)) ([int](30))
    $lg = New-Object System.Drawing.Drawing2D.LinearGradientBrush $inner, $outer, $cIn, $cOut
    $g.FillPath($lg, $path)
    $g.DrawPath($septaPen, $path)

    # Small spike on the outer rim of every other chamber
    if (($i % 2) -eq 0 -and $f -gt 0.05) {
        $tm = ($t0 + $t1) / 2
        $r = $a * [Math]::Exp($k * $tm)
        $len = 10 + 22 * $f
        $ang = $tm + $rot
        $w = 0.09
        $tri = @(
            (New-Pt ($cx + $r * [Math]::Cos($ang - $w)) ($cy + $r * [Math]::Sin($ang - $w))),
            (New-Pt ($cx + ($r + $len) * [Math]::Cos($ang)) ($cy + ($r + $len) * [Math]::Sin($ang))),
            (New-Pt ($cx + $r * [Math]::Cos($ang + $w)) ($cy + $r * [Math]::Sin($ang + $w)))
        )
        $g.FillPolygon($spikeBrush, $tri)
    }
    $i++
}

# Rim highlight along the outer edge
$rim = New-Object System.Collections.Generic.List[System.Drawing.PointF]
for ($t = $start + 1.0; $t -le $thetaMax; $t += 0.05) { $rim.Add((Get-SpiralPt $t)) }
$rimPen = New-Object System.Drawing.Pen (New-Col 140 255 200 140), ([float](3 * $s))
$g.DrawLines($rimPen, $rim.ToArray())

# Glowing core where the spiral starts
Fill-Glow ((Get-SpiralPt 0).X / $s) ((Get-SpiralPt 0).Y / $s) 45 (New-Col 255 255 230 120) 230

# ---------- Mercer Sphere: small, bottom-left ----------
$mx = 108; $my = 400; $mr = 52
Fill-Glow $mx $my 95 (New-Col 255 180 90 255) 140
$sr = New-Object System.Drawing.RectangleF ([float](($mx - $mr) * $s)), ([float](($my - $mr) * $s)), ([float](2 * $mr * $s)), ([float](2 * $mr * $s))
$sb = New-Object System.Drawing.Drawing2D.LinearGradientBrush $sr, (New-Col 255 230 195 255), (New-Col 255 90 25 150), 60
$g.FillEllipse($sb, $sr)
$ringPen = New-Object System.Drawing.Pen (New-Col 230 255 220 120), ([float](6 * $s))
$g.DrawEllipse($ringPen, [float](($mx - 78) * $s), [float](($my - 15) * $s), [float](156 * $s), [float](30 * $s))

# ---------- Respawn arrow ----------
$arrowPen = New-Object System.Drawing.Pen (New-Col 255 250 149 73), ([float](22 * $s))
$arrowPen.StartCap = 'Round'
$arrowPen.CustomEndCap = New-Object System.Drawing.Drawing2D.AdjustableArrowCap 3, 3
$g.DrawArc($arrowPen, [float](28 * $s), [float](28 * $s), [float](456 * $s), [float](456 * $s), 175, 250)

$g.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
