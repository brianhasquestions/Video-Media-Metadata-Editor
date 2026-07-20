# Generates res\app.ico - a film-strip / play-button icon at 16, 24, 32, 48, 64, and 256 px.
# Run from anywhere; writes relative to this script's location. Requires Windows PowerShell (GDI+).
param([string]$OutPath = "$PSScriptRoot\..\res\app.ico")

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

public static class IconMaker
{
    static Bitmap Draw(int size)
    {
        Bitmap bmp = new Bitmap(size, size, PixelFormat.Format32bppArgb);
        using (Graphics g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            int margin = Math.Max(1, (int)(size * 0.03));
            int radius = Math.Max(2, (int)(size * 0.18));
            Rectangle rect = new Rectangle(margin, margin, size - 2 * margin, size - 2 * margin);

            using (GraphicsPath path = new GraphicsPath())
            {
                int d = radius * 2;
                path.AddArc(rect.X, rect.Y, d, d, 180, 90);
                path.AddArc(rect.Right - d, rect.Y, d, d, 270, 90);
                path.AddArc(rect.Right - d, rect.Bottom - d, d, d, 0, 90);
                path.AddArc(rect.X, rect.Bottom - d, d, d, 90, 90);
                path.CloseFigure();
                using (LinearGradientBrush bg = new LinearGradientBrush(rect,
                    Color.FromArgb(255, 38, 49, 79), Color.FromArgb(255, 15, 20, 30),
                    LinearGradientMode.Vertical))
                {
                    g.FillPath(bg, path);
                }
            }

            if (size >= 24)
            {
                using (SolidBrush hole = new SolidBrush(Color.FromArgb(255, 148, 163, 184)))
                {
                    int holeW = Math.Max(2, (int)(size * 0.10));
                    int holeH = Math.Max(2, (int)(size * 0.08));
                    int inset = Math.Max(2, (int)(size * 0.075));
                    for (int i = 0; i < 4; i++)
                    {
                        int y = rect.Y + (int)(rect.Height * (0.10 + 0.24 * i));
                        g.FillRectangle(hole, rect.X + inset, y, holeW, holeH);
                        g.FillRectangle(hole, rect.Right - inset - holeW, y, holeW, holeH);
                    }
                }
            }

            float cx = size / 2.0f;
            float cy = size / 2.0f;
            float tri = size * 0.22f;
            PointF[] pts = new PointF[]
            {
                new PointF(cx - tri * 0.7f, cy - tri),
                new PointF(cx - tri * 0.7f, cy + tri),
                new PointF(cx + tri * 1.1f, cy)
            };
            using (SolidBrush play = new SolidBrush(Color.FromArgb(255, 91, 140, 255)))
            {
                g.FillPolygon(play, pts);
            }
        }

        return bmp;
    }

    static byte[] ToDib(Bitmap bmp)
    {
        int w = bmp.Width;
        int h = bmp.Height;
        int rowBytes = w * 4;
        byte[] pixels = new byte[rowBytes * h];
        BitmapData data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        for (int row = 0; row < h; row++)
        {
            IntPtr src = new IntPtr(data.Scan0.ToInt64() + (long)row * data.Stride);
            Marshal.Copy(src, pixels, (h - 1 - row) * rowBytes, rowBytes);
        }
        bmp.UnlockBits(data);

        int maskRowBytes = ((w + 7) / 8 + 3) & ~3;
        byte[] mask = new byte[maskRowBytes * h];

        using (MemoryStream ms = new MemoryStream())
        using (BinaryWriter bw = new BinaryWriter(ms))
        {
            bw.Write((uint)40);
            bw.Write(w);
            bw.Write(h * 2);
            bw.Write((ushort)1);
            bw.Write((ushort)32);
            bw.Write((uint)0);
            bw.Write((uint)(pixels.Length + mask.Length));
            bw.Write(0); bw.Write(0); bw.Write((uint)0); bw.Write((uint)0);
            bw.Write(pixels);
            bw.Write(mask);
            bw.Flush();

            return ms.ToArray();
        }
    }

    public static int Build(string outPath)
    {
        int[] sizes = new int[] { 16, 24, 32, 48, 64, 256 };
        List<byte[]> dibs = new List<byte[]>();
        foreach (int s in sizes)
        {
            using (Bitmap bmp = Draw(s))
            {
                dibs.Add(ToDib(bmp));
            }
        }

        using (MemoryStream ms = new MemoryStream())
        using (BinaryWriter w = new BinaryWriter(ms))
        {
            w.Write((ushort)0); w.Write((ushort)1); w.Write((ushort)sizes.Length);
            int offset = 6 + 16 * sizes.Length;
            for (int i = 0; i < sizes.Length; i++)
            {
                byte dim = (byte)(sizes[i] >= 256 ? 0 : sizes[i]);
                w.Write(dim); w.Write(dim);
                w.Write((byte)0); w.Write((byte)0);
                w.Write((ushort)1); w.Write((ushort)32);
                w.Write((uint)dibs[i].Length);
                w.Write((uint)offset);
                offset += dibs[i].Length;
            }
            for (int i = 0; i < sizes.Length; i++)
            {
                w.Write(dibs[i]);
            }
            w.Flush();
            File.WriteAllBytes(outPath, ms.ToArray());

            return (int)ms.Length;
        }
    }
}
'@

$dir = Split-Path -Parent $OutPath
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
$bytes = [IconMaker]::Build($OutPath)
Write-Host "Wrote $OutPath ($bytes bytes, 6 sizes)"