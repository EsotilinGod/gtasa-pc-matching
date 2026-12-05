#include "AECutsceneTrackManager.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AEStreamingChannel.h"
#include "AudioTracks.h"
#include "../Core/Timer.h"
#include <stdio.h>
// for MIN_HORIZONTAL_ACCEL and handling.cfg's units, which the original's file works out at startup (84c430-84c4d0,
// ahead of its own initialiser): in every section the original has their initialisers, .rdata (85f0b0), .CRT$XCU
// entries (8a46a0) and .bss (b612c0) between AECollisionAudioEntity.cpp's and this file's own, where LINK puts this
// object's. Android's file includes neither
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// from the DWARF (AECutsceneTrackManager.cpp:24): the cutscene track's one channel
enum eCutsceneStreams
{
    CUTSCENE_STREAM,
};

// PC's fifth entry is AUDIO_TRACK_BEATS_FPRESIDENT (177), where Android's is AUDIO_TRACK_BEATS_GTHANG (178)
Int16 gBeatTrackLookup[14] = {
    AUDIO_TRACK_BEATS_LOWRIDER_EASY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_GTHANG,
    AUDIO_TRACK_BEATS_HOLLYWOOD,
    AUDIO_TRACK_BEATS_FPRESIDENT,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_BEACH_PARTY,
    AUDIO_TRACK_BEATS_END_CREDITS,
    AUDIO_TRACK_BEATS_PROLOG,
    AUDIO_TRACK_BEATS_MISSION_COMPLETE_RESPECT,
    AUDIO_TRACK_BEATS_MISSION_COMPLETE_MONEY,
    AUDIO_TRACK_BEATS_LOWRIDER_HARD,
};

CAECutsceneTrackManager AECutsceneTrackManager;

void CAECutsceneTrackManager::PlayPreloadedCutsceneTrack()
{
    m_bStartCutscenePlayback = true;
    m_bManuallyPauseTrack = false;
}

void CAECutsceneTrackManager::StopCutsceneTrack()
{
    // An if chain, where Android has a switch: the original compares each status for equality in turn, and cl turns
    // any switch over these four (labels in any order, with or without a default) into a range check
    if (m_nCutsceneStatus == CUTSCENE_STARTING || m_nCutsceneStatus == CUTSCENE_WAITING_TO_PLAY ||
        m_nCutsceneStatus == CUTSCENE_READY_TO_PLAY || m_nCutsceneStatus == CUTSCENE_PLAYING)
        m_nCutsceneStatus = CUTSCENE_STOPPING;

    m_bStartCutscenePlayback = false;
    m_bManuallyPauseTrack = false;
}

void CAECutsceneTrackManager::ForceStop()
{
    m_nCutsceneStatus = CUTSCENE_STOPPED;
}

Bool8 CAECutsceneTrackManager::IsCutsceneTrackActive()
{
    return m_nCutsceneStatus != CUTSCENE_STOPPED;
}

Int8 CAECutsceneTrackManager::GetCutsceneTrackStatus()
{
    Int8 TrackStatus;

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
    case CUTSCENE_WAITING_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADING;
        break;
    case CUTSCENE_READY_TO_PLAY:
        TrackStatus = CUTSCENE_TRACK_LOADED;
        break;
    case CUTSCENE_PLAYING:
        TrackStatus = CUTSCENE_TRACK_PLAYING;
        break;
    case CUTSCENE_STOPPING:
    case CUTSCENE_STOPPING_SILENCED:
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
    case CUTSCENE_WAITING_TO_STOP:
        TrackStatus = CUTSCENE_TRACK_STOPPING;
        break;
    default:
        TrackStatus = CUTSCENE_TRACK_STOPPED;
        break;
    }

    return TrackStatus;
}

void CAECutsceneTrackManager::PauseTrack(Bool8 On)
{
    m_bManuallyPauseTrack = On;
}

void CAECutsceneTrackManager::StartTrackPlayback()
{
    AEAudioHardware.DisableBassEq();
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, CUTSCENE_STREAM, 0x27);
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, CUTSCENE_STREAM, -3.0f, false);
    AEAudioHardware.StartTrackPlayback();
}

void CAECutsceneTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;

    if (TIMER_PAUSED || m_bManuallyPauseTrack)
        fFrequencyScalingFactor = 0.0f;
    else
        fFrequencyScalingFactor = 1.0f;

    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, CUTSCENE_STREAM, fFrequencyScalingFactor);
}

void CAECutsceneTrackManager::Service(int TrackPlayTime)
{
    int StreamIndex = 0;  // unused: libGTASA's DWARF (66, const 0)
    // Android has OldPlayTime as an unused local. PC keeps the last play time in a static that starts at -1
    static int OldPlayTime = -1;

    OldPlayTime = m_ActiveSettings.PlayTime;
    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

    switch (m_nCutsceneStatus)
    {
    case CUTSCENE_STARTING:
        AEAudioHardware.PlayTrack(m_RequestedSettings.TrackID, -1, m_RequestedSettings.PlayTime,
                                  m_RequestedSettings.TrackFlags, false, false);
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_PLAY;
        break;
    case CUTSCENE_WAITING_TO_PLAY:
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
            m_nCutsceneStatus = CUTSCENE_READY_TO_PLAY;
        break;
    case CUTSCENE_READY_TO_PLAY:
        if (m_bStartCutscenePlayback)
        {
            StartTrackPlayback();
            m_nCutsceneStatus = CUTSCENE_PLAYING;
            m_bStartCutscenePlayback = false;
        }
        break;
    case CUTSCENE_STOPPING:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_STOPPING_SILENCED:
        AEAudioHardware.StopSound(m_nHardwareClientHandle, CUTSCENE_STREAM);
        m_nCutsceneStatus = CUTSCENE_STOPPING_CHANNELS_STOPPED;
        break;
    case CUTSCENE_STOPPING_CHANNELS_STOPPED:
        AEAudioHardware.StopTrack();
        m_nCutsceneStatus = CUTSCENE_WAITING_TO_STOP;
        break;
    case CUTSCENE_WAITING_TO_STOP:
        // An if chain, where Android has a switch: the original tests STOPPED, READY and then PAUSED, and cl compares
        // a switch's cases in value order whatever their order, default or type
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
            m_nCutsceneStatus = CUTSCENE_STOPPED;
        // the stream is still prepared or paused, so the stop hasn't taken yet: send it again
        else if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY || m_ActiveSettings.PlayTime == STREAM_STATUS_PAUSED)
            AEAudioHardware.StopTrack();
        break;
    case CUTSCENE_PLAYING:
        CheckForPause();
        if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
            m_nCutsceneStatus = CUTSCENE_STOPPED;
        break;
    }
}

void CAECutsceneTrackManager::PreloadCutsceneTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackID = TrackID;
    m_nCutsceneStatus = CUTSCENE_STARTING;

    // PC doesn't call SetPostLoadingTimer, StopTrack, Service or OS_ThreadSleep here, where Android does
    if (bWaitForPreload)
    {
        // the port's guard: a track that cannot open never becomes ready, and this wait is the one that froze the
        // game at the intro cutscene. After a few seconds the cutscene starts without its track
        unsigned long long started = (unsigned long long)CAEAudioUtility::GetCurrentTimeInMilliseconds();
        while (m_nCutsceneStatus != CUTSCENE_READY_TO_PLAY)
        {
            Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
            if ((unsigned long long)CAEAudioUtility::GetCurrentTimeInMilliseconds() - started > 5000)
            {
                fprintf(stderr, "gta_sa: audio: cutscene track %d did not become ready, starting without it\n",
                        (int)TrackID);
                ForceStop();
                break;
            }
        }
    }
}

void CAECutsceneTrackManager::PreloadBeatTrack(Int16 TrackID, Bool8 bWaitForPreload)
{
    PreloadCutsceneTrack(gBeatTrackLookup[TrackID], bWaitForPreload);
}
