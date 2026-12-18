using System.Drawing;
using System.Drawing.Imaging;
using System.IO.Pipes;
using System.Runtime.InteropServices;
using System.Text;
using System.Globalization;
using Sdcb.SimdPaddleOCR;
using Sdcb.SimdPaddleOCR.Models.ChineseV6Tiny;

namespace LinuoOcrWorker;

internal sealed record OcrLine(string Text, float X, float Y, float Width, float Height, int TextStart, int TextLength);
internal sealed record OcrCharacter(string Text, float X, float Y, float Width, float Height, int TextStart, int TextLength);
internal sealed class OcrOutput
{
    public uint Width { get; init; }
    public uint Height { get; init; }
    public string Text { get; set; } = "";
    public List<OcrLine> Lines { get; } = new();
    public List<OcrCharacter> Characters { get; } = new();
}

internal static class Program
{
    private static readonly SemaphoreSlim EngineGate = new(1, 1);
    private static PaddleOcrAll? _engine;

    private static async Task<int> Main(string[] args)
    {
        string? pipeName = null;
        for (int i = 0; i < args.Length - 1; i++)
            if (args[i] == "--pipe") pipeName = args[i + 1];
        if (string.IsNullOrWhiteSpace(pipeName)) return 2;

        try
        {
            await using var pipe = new NamedPipeClientStream(".", pipeName, PipeDirection.InOut, PipeOptions.Asynchronous);
            await pipe.ConnectAsync(30000);
            using var reader = new BinaryReader(pipe, Encoding.UTF8, leaveOpen: true);
            using var writer = new BinaryWriter(pipe, Encoding.UTF8, leaveOpen: true);

            while (pipe.IsConnected)
            {
                int command;
                try { command = reader.ReadInt32(); }
                catch (EndOfStreamException) { break; }
                if (command == 0) break;
                if (command != 1)
                {
                    writer.Write(1);
                    writer.Write("不支持的 OCR 工作命令。");
                    writer.Flush();
                    continue;
                }

                string imagePath = reader.ReadString();
                try
                {
                    OcrOutput output = await RecognizeAsync(imagePath);
                    WriteSuccess(writer, output);
                }
                catch (Exception ex)
                {
                    writer.Write(1);
                    writer.Write(ShortError(ex));
                    writer.Flush();
                }
            }
        }
        catch
        {
            return 3;
        }
        finally
        {
            if (_engine is not null)
            {
                try { _engine.Dispose(); } catch { }
                _engine = null;
            }
        }
        return 0;
    }

    private static string ShortError(Exception ex)
    {
        string message = ex.GetBaseException().Message;
        if (string.IsNullOrWhiteSpace(message)) message = ex.GetType().Name;
        return message.Length > 1200 ? message[..1200] : message;
    }

    private static void WriteSuccess(BinaryWriter writer, OcrOutput output)
    {
        writer.Write(0);
        writer.Write(output.Width);
        writer.Write(output.Height);
        writer.Write(output.Text);
        writer.Write(output.Lines.Count);
        foreach (var line in output.Lines)
        {
            writer.Write(line.Text);
            writer.Write(line.X); writer.Write(line.Y); writer.Write(line.Width); writer.Write(line.Height);
            writer.Write(line.TextStart); writer.Write(line.TextLength);
        }
        writer.Write(output.Characters.Count);
        foreach (var ch in output.Characters)
        {
            writer.Write(ch.Text);
            writer.Write(ch.X); writer.Write(ch.Y); writer.Write(ch.Width); writer.Write(ch.Height);
            writer.Write(ch.TextStart); writer.Write(ch.TextLength);
        }
        writer.Flush();
    }

    private static async Task<OcrOutput> RecognizeAsync(string path)
    {
        if (!File.Exists(path)) throw new FileNotFoundException("找不到待识别图片。", path);
        await EngineGate.WaitAsync();
        try
        {
            if (_engine is null)
            {
                var options = new PaddleOcrOptions
                {
                    LineWorkerCount = 2,
                    DetIntraOpThreads = Math.Min(Environment.ProcessorCount, 4),
                    Detector = new() { Backend = OcrBackend.Cpu, MaxPooledSessions = 1 },
                    Classifier = new() { Backend = OcrBackend.Cpu, MaxPooledSessions = 2 },
                    Recognizer = new() { Backend = OcrBackend.Cpu, MaxPooledSessions = 2 }
                };
                _engine = await PaddleOcrAll.LoadAsync(ChineseV6TinyModels.Default, options, CancellationToken.None);
            }

            using var source = new Bitmap(path);
            if (source.Width <= 0 || source.Height <= 0) throw new InvalidDataException("图片尺寸无效。");
            double scale = Math.Min(1d, Math.Min(4096d / Math.Max(source.Width, source.Height),
                Math.Sqrt(16_000_000d / ((long)source.Width * source.Height))));
            int width = Math.Max(1, (int)Math.Round(source.Width * scale));
            int height = Math.Max(1, (int)Math.Round(source.Height * scale));
            int padding = scale == 1d && height <= 48 && width >= height * 6 ? 48 : 0;

            using var input = new Bitmap(width, height + 2 * padding, PixelFormat.Format32bppArgb);
            using (var graphics = Graphics.FromImage(input))
            {
                Color top = padding > 0 ? source.GetPixel(0, 0) : Color.White;
                graphics.Clear(top.A == 255 ? top : Color.White);
                graphics.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                graphics.DrawImage(source, new Rectangle(0, padding, width, height));
            }

            PaddleOcrResult result = RunOnBitmap(_engine, input);
            return ConvertResult(result, (uint)source.Width, (uint)source.Height,
                (uint)width, (uint)height, padding);
        }
        finally { EngineGate.Release(); }
    }

    private static unsafe PaddleOcrResult RunOnBitmap(PaddleOcrAll engine, Bitmap bitmap)
    {
        int stride = checked(bitmap.Width * 4);
        int length = checked(stride * bitmap.Height);
        var data = bitmap.LockBits(new Rectangle(Point.Empty, bitmap.Size), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        try
        {
            byte[] packed = new byte[length];
            for (int y = 0; y < bitmap.Height; y++)
                Marshal.Copy(IntPtr.Add(data.Scan0, y * data.Stride), packed, y * stride, stride);
            fixed (byte* pointer = packed)
            {
                var pixels = new ReadOnlySpan<byte>(pointer, packed.Length);
                return engine.Run(pixels, bitmap.Width, bitmap.Height, returnCtcAlignment: true,
                    sourceStride: stride, format: ImagePixelFormat.Bgra32);
            }
        }
        finally { bitmap.UnlockBits(data); }
    }

    private static OcrOutput ConvertResult(PaddleOcrResult result, uint originalWidth, uint originalHeight,
        uint inputWidth, uint inputHeight, int padding)
    {
        var output = new OcrOutput { Width = originalWidth, Height = originalHeight };
        var text = new StringBuilder();
        float sx = inputWidth == 0 ? 1 : (float)originalWidth / inputWidth;
        float sy = inputHeight == 0 ? 1 : (float)originalHeight / inputHeight;

        foreach (var line in result.Lines)
        {
            if (string.IsNullOrWhiteSpace(line.Text)) continue;
            var box = line.Box;
            RectangleF bounds = MapBounds(box.X1, box.Y1, box.X2, box.Y2, box.X3, box.Y3, box.X4, box.Y4);
            if (text.Length > 0) text.Append("\r\n");
            int lineStart = text.Length;
            var estimated = line.EstimateCharacterBoxes();

            if (estimated.Length > 0 && string.Concat(estimated.Select(x => x.Text)) == line.Text)
            {
                foreach (var ch in estimated)
                {
                    int start = text.Length;
                    text.Append(ch.Text);
                    RectangleF cb = MapBounds(ch.X1, ch.Y1, ch.X2, ch.Y2, ch.X3, ch.Y3, ch.X4, ch.Y4);
                    output.Characters.Add(new OcrCharacter(ch.Text, cb.X, cb.Y, cb.Width, cb.Height, start, ch.Text.Length));
                }
            }
            else
            {
                AddFallbackCharacters(text, output, line.Text, bounds);
            }
            output.Lines.Add(new OcrLine(line.Text, bounds.X, bounds.Y, bounds.Width, bounds.Height,
                lineStart, text.Length - lineStart));
        }
        output.Text = text.ToString();
        return output;

        RectangleF MapBounds(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4)
        {
            float left = Math.Clamp(Math.Min(Math.Min(x1, x2), Math.Min(x3, x4)) * sx, 0, originalWidth);
            float top = Math.Clamp((Math.Min(Math.Min(y1, y2), Math.Min(y3, y4)) - padding) * sy, 0, originalHeight);
            float right = Math.Clamp(Math.Max(Math.Max(x1, x2), Math.Max(x3, x4)) * sx, left, originalWidth);
            float bottom = Math.Clamp((Math.Max(Math.Max(y1, y2), Math.Max(y3, y4)) - padding) * sy, top, originalHeight);
            return RectangleF.FromLTRB(left, top, right, bottom);
        }
    }

    private static void AddFallbackCharacters(StringBuilder text, OcrOutput output, string line, RectangleF bounds)
    {
        var elements = new List<string>();
        var enumerator = StringInfo.GetTextElementEnumerator(line);
        while (enumerator.MoveNext()) elements.Add(enumerator.GetTextElement());
        if (elements.Count == 0) return;
        float totalWeight = elements.Sum(Weight);
        float x = bounds.Left;
        for (int i = 0; i < elements.Count; i++)
        {
            float width = i == elements.Count - 1 ? bounds.Right - x : bounds.Width * Weight(elements[i]) / totalWeight;
            int start = text.Length;
            text.Append(elements[i]);
            output.Characters.Add(new OcrCharacter(elements[i], x, bounds.Y, Math.Max(1, width), bounds.Height, start, elements[i].Length));
            x += width;
        }
    }

    private static float Weight(string text)
    {
        if (string.IsNullOrEmpty(text)) return 1;
        char c = text[0];
        return c >= 0x2E80 || char.IsPunctuation(c) ? 1f : .58f;
    }
}
