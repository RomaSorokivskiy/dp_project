using System;
using System.Runtime.InteropServices;

namespace ObjectTracker.UI.Services;

[StructLayout(LayoutKind.Sequential)]
public struct DpRect
{
    public int x;
    public int y;
    public int w;
    public int h;
}

[StructLayout(LayoutKind.Sequential)]
public struct DpEngineConfig
{
    public int cameraIndex;
    public int captureWidth;
    public int captureHeight;
    public int procWidth;
    public int procHeight;
    public DpRect roi;
    public DpRect zoneA;
    public DpRect zoneB;
    public int minArea;
    public int thresholdValue;
    public int blurKernel;
    public int morphKernel;
    public int zoneConfirmFrames;
    public int cooldownMs;
    public int preTriggerFrames;
    public int postTriggerFrames;
    public IntPtr outputDir;
}

[StructLayout(LayoutKind.Sequential)]
public struct DpTargetState
{
    public int frameId;
    public int hasTarget;
    public int insideZoneA;
    public int insideZoneB;
    public int eventCount;
    public DpRect bbox;
    public float centroidX;
    public float centroidY;
    public float speedPxS;
    public float processingMs;
    public long captureTimestampUs;
    public long detectTimestampUs;
    public int cameraReady;
    public int isRecording;
    public int staticConfirmed;
    public float captureFps;
    public float presenceScore;
    public int triggerMode;
}

public static class NativeBridge
{
    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_init(ref DpEngineConfig config);

    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_start();

    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_stop();

    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_shutdown();

    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_get_latest_state(out DpTargetState state);

    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_get_latest_frame_rgba(IntPtr dst, int dstSize, out int width, out int height);

    [DllImport("dp_core.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern int dp_get_last_error(IntPtr dst, int dstSize);

    public static string ReadError()
    {
        const int size = 1024;
        IntPtr ptr = Marshal.AllocHGlobal(size);
        try
        {
            int len = dp_get_last_error(ptr, size);
            if (len <= 0)
            {
                return string.Empty;
            }
            return Marshal.PtrToStringAnsi(ptr) ?? string.Empty;
        }
        finally
        {
            Marshal.FreeHGlobal(ptr);
        }
    }

    public static DpEngineConfig CreateDefaultConfig()
    {
        return new DpEngineConfig
        {
            cameraIndex = 0,
            captureWidth = 1280,
            captureHeight = 720,
            procWidth = 640,
            procHeight = 360,
            roi = new DpRect { x = 20, y = 20, w = 600, h = 320 },
            zoneA = new DpRect { x = 120, y = 70, w = 380, h = 210 },
            zoneB = new DpRect { x = 250, y = 120, w = 140, h = 110 },
            minArea = 120,
            thresholdValue = 200,
            blurKernel = 5,
            morphKernel = 3,
            zoneConfirmFrames = 2,
            cooldownMs = 500,
            preTriggerFrames = 36,
            postTriggerFrames = 45,
            outputDir = Marshal.StringToHGlobalAnsi("captures_v14")
        };
    }
}
