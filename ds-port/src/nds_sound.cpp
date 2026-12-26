/* Nintendo DS(i) port: sound (the DS side of src/render/rNDSSDL_mixer.h).
 *
 * The sound hardware mixes 16 channels by itself, each with its own rate, volume and
 * panning, and reads the samples from main RAM. The ARM7 owns the registers; libnds'
 * default ARM7 program sets them on request. So playing costs the ARM9 a message to
 * the ARM7, nothing per sample.
 *
 * libnds' soundPlaySampleChannel() waits for the ARM7's answer (the channel number),
 * although it is known here. The same message is sent without waiting, the answers are
 * thrown away. The rest of libnds' sound functions don't wait.
 */
#include "rNDSSDL_mixer.h"
#include "nds_port.h"

#include <nds.h>
#include <nds/fifocommon.h>
#include <nds/fifomessages.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>

extern bool nds_noSound; // nds_main.cpp

namespace
{

// hardware channels: engines, effects, then two for music
const int ENGINES = 6, EFFECTS = 8, FIRST_EFFECT = ENGINES;

bool s_open = false, s_mute = false;
void ( *s_finished )( int ) = 0;
void ( *s_postMix )( void *, Uint8 *, int ) = 0;
void * s_postMixData = 0;

struct Effect
{
    bool playing;
    Uint32 start, length;   // milliseconds
    int volume;             // 0..128
    int left, right;        // 0..255
};
Effect s_effects[EFFECTS];

struct Loop
{
    void const * owner;     // 0: none
    Mix_Chunk const * chunk;
    float loudness;
    int rate, volume, pan;
};
Loop s_engines[ENGINES];    // what the channels play
Loop s_wanted[ENGINES];     // what they are to play from now on
int s_wantedCount = 0;

void Discard( u32, void * ) {}

void Start( int channel, Mix_Chunk const & chunk, Uint32 offset, int rate, int volume, int pan, bool loop )
{
    // (only a channel that is off can start)
    soundKill( channel );

    FifoMessage msg;
    memset( &msg, 0, sizeof( msg ) );
    msg.type = SOUND_PLAY_MESSAGE;
    msg.SoundPlay.data = chunk.abuf + offset;
    msg.SoundPlay.dataSize = chunk.alen >> 2;
    msg.SoundPlay.freq = rate;
    msg.SoundPlay.volume = volume;
    msg.SoundPlay.pan = pan;
    msg.SoundPlay.loop = loop;
    msg.SoundPlay.format = chunk.bits == 16 ? SoundFormat_16Bit : SoundFormat_8Bit;
    msg.SoundPlay.channel = channel;
    fifoSendDatamsg( FIFO_SOUND, sizeof( msg ), reinterpret_cast< u8 * >( &msg ) );
}

// The hardware plays volume * ( 1 - pan ) left and volume * pan right.
void Convert( float left, float right, int & volume, int & pan )
{
    float const sum = left + right;
    volume = sum >= 1 ? 127 : int( sum * 127 + .5f );
    pan = sum > 0 ? int( 128 * right / sum ) : 64;
    if ( pan > 127 )
        pan = 127;
}

void StopEngine( int channel )
{
    if ( s_engines[channel].owner )
        soundKill( channel );
    s_engines[channel].owner = 0;
}

int EngineOf( void const * owner )
{
    for ( int i = 0; i < ENGINES; ++i )
        if ( s_engines[i].owner == owner )
            return i;
    return -1;
}

// makes the engine channels play s_wanted
void UpdateEngines()
{
    bool keep[ENGINES] = {};
    for ( int i = 0; i < s_wantedCount; ++i )
    {
        int const channel = EngineOf( s_wanted[i].owner );
        if ( channel >= 0 )
            keep[channel] = true;
    }
    for ( int i = 0; i < ENGINES; ++i )
        if ( !keep[i] )
            StopEngine( i );

    for ( int i = 0; i < s_wantedCount; ++i )
    {
        Loop const & want = s_wanted[i];
        int channel = EngineOf( want.owner );
        if ( channel >= 0 && s_engines[channel].chunk == want.chunk )
        {
            Loop const & is = s_engines[channel];
            if ( is.rate != want.rate )
                soundSetFreq( channel, want.rate );
            if ( is.volume != want.volume )
                soundSetVolume( channel, want.volume );
            if ( is.pan != want.pan )
                soundSetPan( channel, want.pan );
        }
        else
        {
            if ( channel < 0 )
                channel = EngineOf( 0 );
            // Each channel starts at another point of the loop (it is there twice),
            // or engines starting together would add up to one very loud one.
            Start( channel, *want.chunk, ( want.chunk->alen / ENGINES * channel ) & ~3u, want.rate, want.volume, want.pan, true );
        }
        s_engines[channel] = want;
    }
    s_wantedCount = 0;
}

void StopAll()
{
    for ( int i = 0; i < ENGINES; ++i )
        StopEngine( i );
    for ( int i = 0; i < EFFECTS; ++i )
        Mix_HaltChannel( i );
}

} // namespace

int Mix_OpenAudio( int, Uint16, int, int )
{
    if ( !s_open )
    {
        fifoSetValue32Handler( FIFO_SOUND, Discard, 0 );
        // No soundEnable(): the ARM7 program has done that before anything else. Again, while
        // it is running, it would only stop all channels and write a zero to 0x027ffe04,
        // which is part of the heap in DSi mode. The console hung around here (6be22bd).
        for ( int i = 0; i < EFFECTS; ++i )
        {
            s_effects[i].playing = false;
            s_effects[i].volume = MIX_MAX_VOLUME;
            s_effects[i].left = s_effects[i].right = 255;
        }
    }
    s_open = true;
    nds_Checkpoint( "sound: open" );
    return 0;
}

void Mix_CloseAudio()
{
    if ( !s_open )
        return;
    s_finished = 0;
    s_postMix = 0;
    StopAll();
    s_open = false;
}

int Mix_QuerySpec( int * frequency, Uint16 * format, int * channels )
{
    *frequency = 32768;
    *format = AUDIO_S16SYS;
    *channels = 2;
    return s_open;
}

int Mix_AllocateChannels( int ) { return EFFECTS; }

// 16 bytes: "NSND", bits per sample, looped (the data is there twice), rate, bytes of data
struct SoundHeader
{
    char magic[4];
    Uint16 bits, looped;
    Uint32 rate, size;
};

Mix_Chunk * Mix_LoadWAV( char const * file )
{
    // The console hung somewhere in here (784768e): one line per file and step, and
    // L at startup leaves the sounds out.
    if ( nds_noSound )
    {
        SDL_SetError( "no sound (L at startup)" );
        return 0;
    }
    char const * name = strrchr( file, '/' );
    nds_Checkpoint( name ? name + 1 : file );
    FILE * f = fopen( file, "rb" );
    if ( !f )
    {
        SDL_SetError( "no sound file %s", file );
        return 0;
    }
    SoundHeader header;
    Mix_Chunk * chunk = 0;
    if ( fread( &header, sizeof( header ), 1, f ) == 1 && !memcmp( header.magic, "NSND", 4 ) &&
         header.size > 0 && header.size < 0x200000 )
    {
        // whole cache lines: the sound hardware doesn't see the data cache
        Uint8 * data = static_cast< Uint8 * >( memalign( 32, ( header.size + 31 ) & ~31u ) );
        char step[48];
        snprintf( step, sizeof( step ), " read %lu to %lx", (unsigned long)header.size, (unsigned long)data );
        nds_Checkpoint( step );
        if ( data && fread( data, header.size, 1, f ) == 1 )
        {
            DC_FlushRange( data, header.size );
            chunk = new Mix_Chunk;
            chunk->allocated = 1;
            chunk->abuf = data;
            chunk->alen = header.looped ? header.size / 2 : header.size;
            chunk->volume = MIX_MAX_VOLUME;
            chunk->bits = header.bits;
            chunk->rate = header.rate;
        }
        else
            free( data );
    }
    fclose( f );
    if ( !chunk )
        SDL_SetError( "bad sound file %s", file );
    return chunk;
}

void Mix_FreeChunk( Mix_Chunk * chunk )
{
    if ( !chunk )
        return;
    // the hardware may be reading it
    StopAll();
    free( chunk->abuf );
    delete chunk;
}

int Mix_PlayChannel( int channel, Mix_Chunk * chunk, int )
{
    if ( !s_open || !chunk || channel < 0 || channel >= EFFECTS )
        return -1;
    Effect & effect = s_effects[channel];
    if ( !s_mute )
    {
        float const scale = effect.volume / ( 255.0f * MIX_MAX_VOLUME );
        int volume, pan;
        Convert( effect.left * scale, effect.right * scale, volume, pan );
        Start( FIRST_EFFECT + channel, *chunk, 0, chunk->rate, volume, pan, false );
    }
    // The ARM7 doesn't tell when a sound ends.
    effect.playing = true;
    effect.start = SDL_GetTicks();
    effect.length = chunk->alen / ( chunk->bits / 8 ) * 1000 / chunk->rate + 20;
    return channel;
}

int Mix_HaltChannel( int channel )
{
    if ( channel < 0 || channel >= EFFECTS || !s_effects[channel].playing )
        return 0;
    s_effects[channel].playing = false;
    soundKill( FIRST_EFFECT + channel );
    if ( s_finished )
        s_finished( channel );
    return 0;
}

// (for the next sound on the channel)
int Mix_Volume( int channel, int volume )
{
    for ( int i = 0; i < EFFECTS; ++i )
        if ( channel == i || channel < 0 )
            s_effects[i].volume = volume;
    return volume;
}

int Mix_SetPanning( int channel, Uint8 left, Uint8 right )
{
    if ( channel < 0 || channel >= EFFECTS )
        return 0;
    s_effects[channel].left = left;
    s_effects[channel].right = right;
    return 1;
}

int Mix_UnregisterAllEffects( int channel ) { return Mix_SetPanning( channel, 255, 255 ); }

void Mix_ChannelFinished( void ( *callback )( int ) ) { s_finished = callback; }

void Mix_SetPostMix( void ( *callback )( void *, Uint8 *, int ), void * userdata )
{
    s_postMix = callback;
    s_postMixData = userdata;
}

void nds_SoundLoop( void const * owner, Mix_Chunk const * chunk, float left, float right, float speed )
{
    if ( !s_open || !chunk )
        return;
    Loop loop;
    Convert( left, right, loop.volume, loop.pan );
    if ( loop.volume <= 0 )
        return;
    loop.owner = owner;
    loop.chunk = chunk;
    // (16 bits in the message; the timer of the hardware can't go below 256 Hz)
    float const rate = speed * chunk->rate;
    loop.rate = rate > 65535 ? 65535 : rate > 300 ? int( rate ) : 300;
    // who has a channel keeps it if about as loud
    loop.loudness = EngineOf( owner ) >= 0 ? ( left + right ) * 1.25f : left + right;

    if ( s_wantedCount < ENGINES )
    {
        s_wanted[s_wantedCount++] = loop;
        return;
    }
    int quietest = 0;
    for ( int i = 1; i < ENGINES; ++i )
        if ( s_wanted[i].loudness < s_wanted[quietest].loudness )
            quietest = i;
    if ( s_wanted[quietest].loudness < loop.loudness )
        s_wanted[quietest] = loop;
}

void nds_SoundLoopEnd( void const * owner )
{
    int const channel = EngineOf( owner );
    if ( owner && channel >= 0 )
        StopEngine( channel );
}

void nds_SoundMute( bool mute )
{
    if ( mute && !s_mute )
        StopAll();
    s_mute = mute;
}

void nds_SoundStop()
{
    StopAll();
}

void nds_SoundUpdate()
{
    if ( !s_open )
        return;
    Uint32 const now = SDL_GetTicks();
    for ( int i = 0; i < EFFECTS; ++i )
    {
        if ( s_effects[i].playing && now - s_effects[i].start >= s_effects[i].length )
        {
            s_effects[i].playing = false;
            if ( s_finished )
                s_finished( i );
        }
    }
    // (the game's calculation of volume and pitch costs ~30 us per cycle)
    static Uint32 last = 0;
    if ( s_mute || now - last < 30 )
        return;
    last = now;
    s_wantedCount = 0;
    if ( s_postMix )
        s_postMix( s_postMixData, 0, 0 );
    UpdateEngines();
}

struct _Mix_Music { int unused; };

// (not 0: the game would complain about every track)
Mix_Music * Mix_LoadMUS( char const * )
{
    static _Mix_Music silence;
    return &silence;
}
