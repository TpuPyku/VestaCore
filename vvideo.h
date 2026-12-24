// vvideo.h - VestaCore: VestaHome's video (BoomboxCE plays YouTube from the phone with it).
// Video through the stock shell's GStreamer 0.10 (\ResidentFlash\navigation\app, the CSR SDK its own player
// uses): playbin2 with ddrawsink in our window and waveoutsink, loaded at run time (the exe still imports
// COREDLL + WS2 only). The PC build has no GStreamer: VideoLoad fails there.
#ifndef VVIDEO_H
#define VVIDEO_H

enum { VID_NONE, VID_PLAYING, VID_PAUSED, VID_ENDED, VID_ERROR };

typedef void (*VideoLogFn)(const wchar_t* fmt, ...);

bool VideoLoad(VideoLogFn log, wchar_t* why, int whyCap);   // once; false with the reason
// Plays the file (or an http:// address: playbin2 takes it as it is) into `wnd` (its whole client area); stretch = fill the window, otherwise the picture keeps
// its proportions.
bool VideoOpen(const wchar_t* path, HWND wnd, bool stretch, wchar_t* why, int whyCap);
void VideoPause(bool pause);
void VideoSetStretch(bool stretch);
void VideoStop();
void VideoSeek(double sec);
bool VideoTimes(double* pos, double* len);   // seconds; false = nothing open
bool VideoSilent();                          // open without the sound: the unit's sound output does not play
bool VideoStarted();                         // the picture goes (false: the file's tables still come)
void VideoExpose();                          // the window moved or changed size
// Every 250 ms while a video is open: the bus messages. Returns the state; on VID_ERROR, why = the text.
int  VideoPoll(wchar_t* why, int whyCap);

#endif
