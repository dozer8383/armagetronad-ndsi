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

// DS replacement for SDL_mixer (ds-port/src/nds_sound.cpp): the DS' sound hardware
// mixes up to 16 channels itself. Six are for the engines (nds_SoundLoop), eight for
// effects (the Mix_ functions), two are reserved for music. Music isn't implemented
// yet: tracks load, but don't play.

#include "rNDSSDL.h"

#define MIX_MAX_VOLUME 128
#define MIX_INIT_OGG   0x10
#define MIX_INIT_MOD   0x02

struct Mix_Chunk
{
    int allocated;
    Uint8 * abuf;       // PCM, flushed from the data cache
    Uint32 alen;        // bytes; a looped sound has twice that in abuf
    Uint8 volume;
    Uint8 bits;         // 8 or 16
    Uint32 rate;        // samples per second
};
struct _Mix_Music;
typedef struct _Mix_Music Mix_Music;

typedef enum
{
    MUS_NONE, MUS_CMD, MUS_WAV, MUS_MOD, MUS_MID, MUS_OGG, MUS_MP3, MUS_MP3_MAD_UNUSED,
    MUS_FLAC, MUS_MODPLUG_UNUSED, MUS_OPUS
} Mix_MusicType;

inline int  Mix_Init( int flags ) { return flags; }
inline void Mix_Quit() {}
int  Mix_OpenAudio( int frequency, Uint16 format, int channels, int chunkSize );
void Mix_CloseAudio();
int  Mix_QuerySpec( int * frequency, Uint16 * format, int * channels );
int  Mix_AllocateChannels( int wanted ); // returns how many there are

// loads a file made by ds-port/tools/sndconv.py
Mix_Chunk * Mix_LoadWAV( char const * file );
void Mix_FreeChunk( Mix_Chunk * chunk );
int  Mix_PlayChannel( int channel, Mix_Chunk * chunk, int loops ); // plays once
int  Mix_HaltChannel( int channel );
int  Mix_Volume( int channel, int volume );
int  Mix_SetPanning( int channel, Uint8 left, Uint8 right );
inline int  Mix_SetPosition( int, Sint16, Uint8 ) { return 0; }
int  Mix_UnregisterAllEffects( int channel );
void Mix_ChannelFinished( void ( *callback )( int ) );
// The callback gets no buffer: it has to call nds_SoundLoop for what should be heard.
void Mix_SetPostMix( void ( *callback )( void *, Uint8 *, int ), void * userdata );

// For the callback above: the looped sound of owner is to be heard at this volume (0..1
// per side) and speed. The loudest ones get a channel; who doesn't ask any more is stopped.
void nds_SoundLoop( void const * owner, Mix_Chunk const * chunk, float left, float right, float speed );
void nds_SoundLoopEnd( void const * owner ); // at once
void nds_SoundMute( bool mute );
void nds_SoundStop(); // everything, until the next nds_SoundUpdate
void nds_SoundUpdate(); // each frame

Mix_Music * Mix_LoadMUS( char const * file );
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

inline char const * Mix_GetError() { return SDL_GetError(); }

#endif
