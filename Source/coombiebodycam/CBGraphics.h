// COOMBIE BODYCAM - graphics quality presets: scalability groups + TSR upscaling + the expensive
// features (Lumen quality, volumetric fog, shadow resolution) in one switch, so "high FPS" and
// "maximum quality" are a menu choice instead of a rebuild.
#pragma once

#include "CoreMinimal.h"

namespace CBGraphics
{
	enum : int32 { Performance = 0, Balanced, Quality, Ultra, Cinematic, Count };

	/** Display name (Turkish) and one-line hint for the menu. */
	COOMBIEBODYCAM_API const TCHAR* Name(int32 Preset);
	COOMBIEBODYCAM_API const TCHAR* Hint(int32 Preset);
	/** Apply and remember (GameUserSettings). Safe to call every level load. */
	COOMBIEBODYCAM_API void Apply(int32 Preset);
	/** Preset last applied (from GameUserSettings), Quality by default. */
	COOMBIEBODYCAM_API int32 Current();
	/** true when the preset turns volumetric fog on (fog components should then enable it) */
	COOMBIEBODYCAM_API bool VolumetricFog();
	/** Ultra/Cinematic: allow hardware ray tracing for Lumen when the GPU supports it (A12.3). */
	COOMBIEBODYCAM_API bool HardwareRayTracing();
	/** The lobby forces GI/reflections off (studio lighting); runs get the preset's Lumen setting. */
	COOMBIEBODYCAM_API void SetInMenu(bool bMenu);
	/** A33: hand-made maps (castle, forest, village, derelict): thousands of Nanite pieces make hardware ray tracing cost up to 15 ms for the same picture */
	COOMBIEBODYCAM_API void SetAuthoredMap(bool bAuthored);
}
