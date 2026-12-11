param([int]$Size, [string]$Out)
# Somersloop & Mercer Sphere Respawn logo. The Somersloop is drawn after the in-game look:
# a beige, twisted, horn-like shell with glowing pink veins on grey rocks, under a red core in a pink swirl.
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap $Size, $Size
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'AntiAlias'
$s = $Size / 512.0
function New-Pt([double]$x, [double]$y) { New-Object System.Drawing.PointF ([float]($x * $s)), ([float]($y * $s)) }
function New-Col($a, $r, $gr, $b) { [System.Drawing.Color]::FromArgb($a, $r, $gr, $b) }
function New-Pen($color, [double]$width) {
    $p = New-Object System.Drawing.Pen $color, ([float]($width * $s))
    $p.StartCap = 'Round'; $p.EndCap = 'Round'; $p.LineJoin = 'Round'
    $p
}
function Add-Glow($cx, $cy, $r, $color, $alpha) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddEllipse([float](($cx - $r) * $s), [float](($cy - $r) * $s), [float](2 * $r * $s), [float](2 * $r * $s))
    $pgb = New-Object System.Drawing.Drawing2D.PathGradientBrush $path
    $pgb.CenterColor = New-Col $alpha $color.R $color.G $color.B
    $pgb.SurroundColors = @((New-Col 0 $color.R $color.G $color.B))
    $g.FillPath($pgb, $path)
}
# A lobe of the shell: from the left of its base up to a pointed tip, and back down to the right of its base.
function New-Lobe($bl, $c1, $c2, $tip, $c3, $c4, $br) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddBezier((New-Pt $bl[0] $bl[1]), (New-Pt $c1[0] $c1[1]), (New-Pt $c2[0] $c2[1]), (New-Pt $tip[0] $tip[1]))
    $path.AddBezier((New-Pt $tip[0] $tip[1]), (New-Pt $c3[0] $c3[1]), (New-Pt $c4[0] $c4[1]), (New-Pt $br[0] $br[1]))
    $path.CloseFigure()
    $path
}
function Fill-Lobe($path, $light, $dark, $angle) {
    $bounds = $path.GetBounds()
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush $bounds, $light, $dark, ([float]$angle)
    $g.FillPath($brush, $path)
    $g.DrawPath((New-Pen (New-Col 255 92 70 50) 3), $path)
}
# A glowing pink vein: a jagged line along a curve, a wide soft stroke under a thin bright one.
function Draw-Vein($p0, $p1, $p2, $p3) {
    $pts = New-Object System.Collections.Generic.List[System.Drawing.PointF]
    $n = 22
    for ($i = 0; $i -le $n; $i++) {
        $t = $i / $n; $u = 1 - $t
        $x = $u*$u*$u*$p0[0] + 3*$u*$u*$t*$p1[0] + 3*$u*$t*$t*$p2[0] + $t*$t*$t*$p3[0]
        $y = $u*$u*$u*$p0[1] + 3*$u*$u*$t*$p1[1] + 3*$u*$t*$t*$p2[1] + $t*$t*$t*$p3[1]
        $jag = if ($i -eq 0 -or $i -eq $n) { 0 } else { 4.5 * [Math]::Sin($i * 2.7 + $p0[1]) }
        $pts.Add((New-Pt ($x + 0.4 * $jag) ($y + $jag)))
    }
    $arr = $pts.ToArray()
    $g.DrawLines((New-Pen (New-Col 80 255 60 200) 14), $arr)
    $g.DrawLines((New-Pen (New-Col 255 255 90 215) 5), $arr)
    $g.DrawLines((New-Pen (New-Col 255 255 225 250) 1.8), $arr)
}

# ---------- Background: dusky violet ----------
$bgRect = New-Object System.Drawing.Rectangle 0, 0, $Size, $Size
$bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush $bgRect, (New-Col 255 34 18 52), (New-Col 255 16 10 28), 90
$g.FillRectangle($bg, $bgRect)

# ---------- Swirl above: red core in pink-purple ribbons ----------
$sx = 262; $sy = 128
Add-Glow $sx $sy 120 (New-Col 255 230 60 170) 110
Add-Glow $sx $sy 58 (New-Col 255 255 70 70) 230
$ribbons = @(
    @(70, 30, 200, 9, 200), @(55, 210, 150, 7, 230), @(90, 120, 110, 6, 150),
    @(40, 300, 170, 6, 255), @(105, 250, 80, 5, 120), @(78, 340, 95, 5, 170)
)
foreach ($r in $ribbons) {
    $rad = $r[0]
    $pen = New-Pen (New-Col $r[4] 240 90 235) $r[3]
    $g.DrawArc($pen, [float](($sx - $rad) * $s), [float](($sy - $rad * 0.8) * $s), [float](2 * $rad * $s), [float](1.6 * $rad * $s), [float]$r[1], [float]$r[2])
}
# The red curved shape in the middle of the swirl
$core = New-Object System.Drawing.Drawing2D.GraphicsPath
$core.AddBezier((New-Pt 222 132), (New-Pt 238 96), (New-Pt 290 98), (New-Pt 304 118))
$core.AddBezier((New-Pt 304 118), (New-Pt 282 112), (New-Pt 262 124), (New-Pt 270 150))
$core.AddBezier((New-Pt 270 150), (New-Pt 252 140), (New-Pt 236 140), (New-Pt 222 132))
$core.CloseFigure()
$g.FillPath((New-Object System.Drawing.Drawing2D.LinearGradientBrush ($core.GetBounds()), (New-Col 255 255 120 110), (New-Col 255 190 30 50), ([float]70)), $core)
$g.DrawBezier((New-Pen (New-Col 255 255 140 245) 5), (New-Pt 226 128), (New-Pt 244 100), (New-Pt 284 100), (New-Pt 300 116))

# ---------- Grey rocks ----------
$rockLight = New-Col 255 150 148 155
$rockDark = New-Col 255 74 72 80
$rocks = @(
    @(130, 470, 150, 418, 205, 402, 240, 430, 232, 480),
    @(300, 482, 292, 428, 336, 404, 382, 420, 398, 478),
    @(200, 490, 214, 440, 262, 428, 312, 446, 322, 492)
)
foreach ($r in $rocks) {
    $pts = @()
    for ($i = 0; $i -lt $r.Length; $i += 2) { $pts += New-Pt $r[$i] $r[$i + 1] }
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddPolygon($pts)
    $g.FillPath((New-Object System.Drawing.Drawing2D.LinearGradientBrush ($path.GetBounds()), $rockLight, $rockDark, ([float]60)), $path)
    $g.DrawPath((New-Pen (New-Col 255 50 48 56) 3), $path)
}

# ---------- Somersloop shell: one twisted, bulbous horn ----------
$beigeLight = New-Col 255 240 222 188
$beigeMid = New-Col 255 200 172 130
$beigeDark = New-Col 255 120 92 66
$outlinePen = New-Pen (New-Col 255 86 64 46) 3

# Curling tips at the top, behind the body
$tips = @(
    @(@(214, 262), @(196, 236), @(176, 206), @(170, 176), @(200, 196), @(226, 222), @(244, 250)),
    @(@(250, 246), @(256, 214), @(270, 186), @(292, 160), @(298, 192), @(292, 220), @(286, 244)),
    @(@(290, 252), @(312, 230), @(336, 214), @(366, 206), @(350, 232), @(330, 254), @(314, 274))
)
foreach ($t in $tips) {
    $tip = New-Lobe $t[0] $t[1] $t[2] $t[3] $t[4] $t[5] $t[6]
    Fill-Lobe $tip $beigeMid $beigeDark 60
}

# Body silhouette: wide and round at the bottom, twisting to a point at the top
$body = New-Object System.Drawing.Drawing2D.GraphicsPath
$body.AddBezier((New-Pt 182 456), (New-Pt 128 390), (New-Pt 170 300), (New-Pt 270 236))
$body.AddBezier((New-Pt 270 236), (New-Pt 340 286), (New-Pt 396 380), (New-Pt 352 456))
$body.CloseFigure()
$g.FillPath((New-Object System.Drawing.Drawing2D.LinearGradientBrush ($body.GetBounds()), $beigeLight, $beigeDark, ([float]25)), $body)

# Diagonal folds wrapping around it, clipped to the body: a shadow under each fold and a light ridge above it
$g.SetClip($body)
foreach ($yL in @(470, 414, 358, 302)) {
    $c0 = @(140, $yL); $c1 = @(200, ($yL + 14)); $c2 = @(318, ($yL - 120)); $c3 = @(404, ($yL - 112))
    $shadow = New-Object System.Drawing.Drawing2D.GraphicsPath
    $shadow.AddBezier((New-Pt $c0[0] $c0[1]), (New-Pt $c1[0] $c1[1]), (New-Pt $c2[0] $c2[1]), (New-Pt $c3[0] $c3[1]))
    $shadow.AddLine((New-Pt $c3[0] $c3[1]), (New-Pt $c3[0] ($c3[1] + 26)))
    $shadow.AddBezier((New-Pt $c3[0] ($c3[1] + 26)), (New-Pt $c2[0] ($c2[1] + 26)), (New-Pt $c1[0] ($c1[1] + 26)), (New-Pt $c0[0] ($c0[1] + 26)))
    $shadow.CloseFigure()
    $g.FillPath((New-Object System.Drawing.SolidBrush (New-Col 80 60 38 24)), $shadow)
    $g.DrawBezier((New-Pen (New-Col 255 96 70 50) 4), (New-Pt $c0[0] $c0[1]), (New-Pt $c1[0] $c1[1]), (New-Pt $c2[0] $c2[1]), (New-Pt $c3[0] $c3[1]))
    $g.DrawBezier((New-Pen (New-Col 110 255 245 225) 3), (New-Pt $c0[0] ($c0[1] - 7)), (New-Pt $c1[0] ($c1[1] - 7)), (New-Pt $c2[0] ($c2[1] - 7)), (New-Pt $c3[0] ($c3[1] - 7)))
    # A glowing pink vein running along the middle of the band above this fold
    Draw-Vein @(150, ($yL - 28)) @(206, ($yL - 16)) @(312, ($yL - 146)) @(398, ($yL - 140))
}
$g.ResetClip()
$g.DrawPath($outlinePen, $body)

# ---------- Mercer Sphere: small, bottom-left ----------
$mx = 92; $my = 418; $mr = 44
Add-Glow $mx $my 82 (New-Col 255 180 90 255) 130
$sr = New-Object System.Drawing.RectangleF ([float](($mx - $mr) * $s)), ([float](($my - $mr) * $s)), ([float](2 * $mr * $s)), ([float](2 * $mr * $s))
$sb = New-Object System.Drawing.Drawing2D.LinearGradientBrush $sr, (New-Col 255 230 195 255), (New-Col 255 90 25 150), 60
$g.FillEllipse($sb, $sr)
$g.DrawEllipse((New-Pen (New-Col 230 255 220 120) 5), [float](($mx - 66) * $s), [float](($my - 12) * $s), [float](132 * $s), [float](24 * $s))

# ---------- Respawn arrow ----------
$arrowPen = New-Object System.Drawing.Pen (New-Col 255 250 149 73), ([float](22 * $s))
$arrowPen.StartCap = 'Round'
$arrowPen.CustomEndCap = New-Object System.Drawing.Drawing2D.AdjustableArrowCap 3, 3
$g.DrawArc($arrowPen, [float](28 * $s), [float](28 * $s), [float](456 * $s), [float](456 * $s), 165, 250)

$g.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
