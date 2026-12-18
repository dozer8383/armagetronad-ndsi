/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2026  Armagetron Advanced Development Team

**************************************************************************

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

***************************************************************************

*/

#ifndef ArmageTron_NDSSDL_MIXER_H
#define ArmageTron_NDSSDL_MIXER_H

// DS placeholder for SDL_mixer: everything fails or does nothing, so the game
// runs silently (Mix_OpenAudio fails, so the sound system stays off). To be
// replaced by a maxmod backend.

#include "rNDSSDL.h"

#define MIX_MAX_VOLUME 128
#define MIX_INIT_OGG   0x10
#define MIX_INIT_MOD   0x02

struct Mix_Chunk { int allocated; Uint8 * abuf; Uint32 alen; Uint8 volume; };
struct _Mix_Music;
typedef struct _Mix_Music Mix_Music;

typedef enum
{
    MUS_NONE, MUS_CMD, MUS_WAV, MUS_MOD, MUS_MID, MUS_OGG, MUS_MP3, MUS_MP3_MAD_UNUSED,
    MUS_FLAC, MUS_MODPLUG_UNUSED, MUS_OPUS
} Mix_MusicType;

inline int  Mix_Init( int ) { return 0; }
inline void Mix_Quit() {}
inline int  Mix_OpenAudio( int, Uint16, int, int ) { return -1; }
inline void Mix_CloseAudio() {}
inline int  Mix_QuerySpec( int *, Uint16 *, int * ) { return 0; }
inline int  Mix_AllocateChannels( int ) { return 0; }

inline Mix_Chunk * Mix_LoadWAV( char const * ) { return 0; }
inline void Mix_FreeChunk( Mix_Chunk * ) {}
inline int  Mix_PlayChannel( int, Mix_Chunk *, int ) { return -1; }
inline int  Mix_HaltChannel( int ) { return 0; }
inline int  Mix_Volume( int, int ) { return 0; }
inline int  Mix_SetPanning( int, Uint8, Uint8 ) { return 0; }
inline int  Mix_SetPosition( int, Sint16, Uint8 ) { return 0; }
inline int  Mix_UnregisterAllEffects( int ) { return 0; }
inline void Mix_ChannelFinished( void (*)( int ) ) {}
inline void Mix_SetPostMix( void (*)( void *, Uint8 *, int ), void * ) {}

inline Mix_Music * Mix_LoadMUS( char const * ) { return 0; }
inline void Mix_FreeMusic( Mix_Music * ) {}
inline int  Mix_PlayMusic( Mix_Music *, int ) { return -1; }
inline int  Mix_HaltMusic() { return 0; }
inline int  Mix_FadeOutMusic( int ) { return 0; }
inline void Mix_PauseMusic() {}
inline void Mix_ResumeMusic() {}
inline int  Mix_PausedMusic() { return 0; }
inline int  Mix_PlayingMusic() { return 0; }
inline int  Mix_VolumeMusic( int ) { return 0; }
inline Mix_MusicType Mix_GetMusicType( Mix_Music const * ) { return MUS_NONE; }
inline void Mix_HookMusicFinished( void (*)() ) {}

inline char const * Mix_GetError() { return "no sound on the DS yet"; }

#endif
