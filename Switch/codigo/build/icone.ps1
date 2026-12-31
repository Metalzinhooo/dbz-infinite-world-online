# Desenha o icone do DBLauncher (256x256): a esfera de quatro estrelas sobre a moldura laranja do launcher.
Add-Type -AssemblyName System.Drawing
$b = New-Object Drawing.Bitmap 512, 512
$g = [Drawing.Graphics]::FromImage($b)
$g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'
function Cor($h) { [Drawing.ColorTranslator]::FromHtml($h) }
function Deg($r, $a, $b2) { New-Object Drawing.Drawing2D.LinearGradientBrush $r, (Cor $a), (Cor $b2), 90 }
$tudo = New-Object Drawing.Rectangle 0, 0, 512, 512
$g.FillRectangle((Deg $tudo '#FF9A48' '#E0540C'), $tudo)
$faixa = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(40, 255, 255, 255))
foreach ($i in 0..5) { $x = $i * 120 - 60
    $g.FillPolygon($faixa, [Drawing.PointF[]]@((New-Object Drawing.PointF ($x + 190), 0), (New-Object Drawing.PointF ($x + 250), 0), (New-Object Drawing.PointF ($x + 60), 512), (New-Object Drawing.PointF $x, 512))) }
# esfera
$g.FillEllipse((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(70, 0, 0, 0))), 96, 46, 332, 332)
$bola = New-Object Drawing.Drawing2D.GraphicsPath; $bola.AddEllipse(90, 30, 332, 332)
$luz = New-Object Drawing.Drawing2D.PathGradientBrush $bola
$luz.CenterPoint = New-Object Drawing.PointF 185, 115
$luz.CenterColor = Cor '#FFF2A8'; $luz.SurroundColors = [Drawing.Color[]]@((Cor '#F08A00'))
$g.FillPath($luz, $bola)
$g.DrawEllipse((New-Object Drawing.Pen (Cor '#7A2E00'), 8), 90, 30, 332, 332)
foreach ($c in @(@(212, 152), @(302, 152), @(212, 242), @(302, 242))) {
    $p = foreach ($k in 0..9) { $r = if ($k % 2) { 17 } else { 42 }; $a = [Math]::PI * ($k / 5.0 - 0.5)
        New-Object Drawing.PointF ([float]($c[0] + $r * [Math]::Cos($a))), ([float]($c[1] + $r * [Math]::Sin($a))) }
    $g.FillPolygon((New-Object Drawing.SolidBrush (Cor '#C81810')), [Drawing.PointF[]]$p)
}
# nome e versao
$g.FillRectangle((New-Object Drawing.SolidBrush (Cor '#141E2C')), 0, 380, 512, 132)
$meio = New-Object Drawing.StringFormat; $meio.Alignment = 'Center'; $meio.LineAlignment = 'Center'
$f = New-Object Drawing.Font 'Arial', 62, ([Drawing.FontStyle]::Bold), ([Drawing.GraphicsUnit]::Pixel)
$g.DrawString('DBLauncher', $f, [Drawing.Brushes]::White, (New-Object Drawing.RectangleF 0, 384, 512, 76), $meio)
$f2 = New-Object Drawing.Font 'Arial', 40, ([Drawing.FontStyle]::Bold), ([Drawing.GraphicsUnit]::Pixel)
$g.DrawString('2.0', $f2, (New-Object Drawing.SolidBrush (Cor '#FFCE3C')), (New-Object Drawing.RectangleF 0, 452, 512, 50), $meio)
$p256 = New-Object Drawing.Bitmap 256, 256
$g2 = [Drawing.Graphics]::FromImage($p256); $g2.InterpolationMode = 'HighQualityBicubic'; $g2.DrawImage($b, 0, 0, 256, 256)
$enc = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
$par = New-Object Drawing.Imaging.EncoderParameters 1
$par.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 92L
$p256.Save((Join-Path $PSScriptRoot '..\nxcc\icone.jpg'), $enc, $par)
