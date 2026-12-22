#ifndef NATIVE_RENDERER_H
#define NATIVE_RENDERER_H

#include <platform/native_renderer_types.h>

bool NativeRenderer_BeginSample(void);
void NativeRenderer_EndSample(void);
// Call before initialising, for a run that must never show a window.
void NativeRenderer_RequestHiddenWindow(void);
int NativeRenderer_InitialiseRender(char *windowName, int width, int height, int fullscreen);
int NativeRenderer_InitialisePSX(void);
void NativeRenderer_Shutdown(void);
bool NativeRenderer_UploadLevelMesh(const void *vertices, int vertexBytes, const void *indices, int indexBytes);
void NativeRenderer_ReleaseLevelMesh(void);
void NativeRenderer_ResetDevice(void);
void NativeRenderer_BeginScene(void);
void NativeRenderer_EndScene(void);
void NativeRenderer_ApplyWorldEffects(bool timeStop, bool fxaa);
void NativeRenderer_EndGpuFrame(void);
void NativeRenderer_FinishGpuMeasurements(void);
int NativeRenderer_UpdateSwapIntervalState(int swapInterval);
void NativeRenderer_SwapWindow(int samplePhase);
void NativeRenderer_StoreFrameBuffer(int x, int y, int w, int h);
void NativeRenderer_PresentVRAMRect(int x, int y, int w, int h);
void NativeRenderer_PresentVRAMRect4x3(int x, int y, int w, int h);
// Present the main render target directly to the window viewport, skipping the
// VRAM roundtrip. Used by every render-scale mode except Original; the packed
// PSX-sized VRAM copy is still produced for feedback effects.
// Returns false if the target or viewport is unavailable. The scene retains
// the corresponding VRAM rectangle for that fallback.
bool NativeRenderer_TryPresentMainRenderTarget(void);
// True when the player's render-scale mode presents through the direct blit
// (any mode except Original). Platform_EndScene picks its present path off it.
int NativeRenderer_UsesDirectPresent(void);
void NativeRenderer_SaveVRAM(const char *outputFileName, int x, int y, int width, int height, int readFromFramebuffer);
void NativeRenderer_Clear(int x, int y, int w, int h, u8 r, u8 g, u8 b);
void NativeRenderer_ClearVRAM(int x, int y, int w, int h, u8 r, u8 g, u8 b);
void NativeRenderer_CopyVRAM(u16 *src, int x, int y, int w, int h, int dstX, int dstY);
void NativeRenderer_ReadVRAM(u16 *dst, int x, int y, int dstW, int dstH);
enum NativeClutBlend
{
	NATIVE_CLUT_OPAQUE,
	NATIVE_CLUT_MIXED,
	NATIVE_CLUT_BLENDED,
};
enum NativeClutBlend NativeRenderer_ClutBlend(u16 clut, bool eightBit);
void NativeRenderer_UpdateVRAM(void);
u32 NativeRenderer_UploadTrackMap(const u16 *pixels);
// The one full colour track preview texture, replaced by each upload. 0 on failure.
unsigned int NativeRenderer_UploadTrackPreview(const unsigned char *rgb, int pitch, int width, int height);
struct SDL_Surface;
// Keeps a copy of the next finished game frame, cropped to 4:3.
void NativeRenderer_RequestFrameCapture(void);
void NativeRenderer_CaptureFrameIfRequested(void);
struct SDL_Surface *NativeRenderer_ReadFrame(bool cropPreview);
// Transfers the captured RGB frame to the caller, or NULL if none was taken.
struct SDL_Surface *NativeRenderer_TakeFrameCapture(int width, int height);
u32 NativeRenderer_UploadCharacterIcon(const u16 *pixels);
// A HUD icon of any size, valid until renderer shutdown.
u32 NativeRenderer_UploadIcon(const u16 *pixels, int width, int height);
// Uploaded icon handles remain valid until this reset or renderer shutdown.
void NativeRenderer_ClearCharacterIcons(void);
int NativeRenderer_GetVRAMStateSize(void);
int NativeRenderer_CaptureVRAMState(void *dst, int dstSize);
int NativeRenderer_RestoreVRAMState(const void *src, int srcSize);
TextureID NativeRenderer_GetVRAMTexture(void);
TextureID NativeRenderer_GetWhiteTexture(void);
bool NativeRenderer_SupportsStpAverage(void);
void NativeRenderer_SetBlendMode(BlendMode blendMode);
void NativeRenderer_SetStencilMode(int drawPrim);
// Line rasterization for one batch; the F1 debug mode keeps it on regardless.
void NativeRenderer_SetViewWireframe(bool wireframe);
void NativeRenderer_ClearWireframeBackground(void);
// Recolors the bound world shader by green level; NULL keeps the true colors.
enum { NATIVE_VIEW_TONE_COLORS = 16 };
void NativeRenderer_SetViewTone(const u16 *palette);
void NativeRenderer_SetOffscreenState(const RECT16 *offscreenRect, int enable);
void NativeRenderer_SetProjection(const RECT16 *drawRect, const DISPENV *displayEnv, int offscreen);
void NativeRenderer_SetupClipMode(const RECT16 *clipRect, const DISPENV *displayEnv, int enable);
void NativeRenderer_SetTexture(TextureID texture, TexFormat texFormat);
void NativeRenderer_SetOverrideTextureSize(int width, int height);
void NativeRenderer_SetPSXTextureSemiTransPass(int pass);
void NativeRenderer_SetPSXTextureOutputSTP(int enabled);
void NativeRenderer_SetPSXDrawMaskSet(int maskSet);
void NativeRenderer_UpdateVertexBuffer(const GrVertex *vertices, int count, const u16 *indices, int elements,
                                       const struct NativeLevelTriangle *commands, int commandCount);
enum NativeClutBlend NativeRenderer_PrepareTextures(GrVertex *vertices, int count, bool baseOnly);
enum NativeClutBlend NativeRenderer_PrepareLevelAnisotropy(struct NativeLevelTriangle *commands, int count);
void NativeRenderer_EndSubmission(void);
void NativeRenderer_DrawTriangles(int startVertex, int triangles, enum NativeGeometry geometry);
void NativeRenderer_PushDebugLabel(const char *label);
void NativeRenderer_PopDebugLabel(void);

#endif
