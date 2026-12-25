## XVFI CUDA interpolation

FrameMeld Free now includes **XVFI CUDA (X4K1000FPS)** in the Engine list. On a compatible NVIDIA GPU, you can generate intermediate frames at **2× or 4×** the source frame rate. For example, a 30 FPS input can be exported at 60 or 120 FPS.

To try it, select **XVFI CUDA (X4K1000FPS)** and open **Runtime Downloads**. Install the XVFI model and any missing Python or FFmpeg runtime shown there. The model downloads separately from Hugging Face, so the Windows application archive stays small. The Free pipeline uses temporary PNG frames on disk during interpolation.

## Check for updates

Starting with v1.6.0, FrameMeld Free checks the latest GitHub Release in the background each time the app opens. When a newer version is available, the update dialog shows the notes from that release and offers a **Download update from GitHub** button. You can also select **Check for updates** at any time to see the current status.

## Download and run

Download **FrameMeld-v1.6.0-win64.7z** from the release assets, extract the full archive, and launch **dist/FrameMeld/FrameMeld.exe**. If you are upgrading from v1.5.1 or earlier, download this release manually once to get the new update checker.
