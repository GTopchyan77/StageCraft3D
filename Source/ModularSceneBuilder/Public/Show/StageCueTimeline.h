// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Show/ShowControlTypes.h"

/** Where one cue sits on its sequence's timeline (Docs/ADR/0026 §2): seconds after the GO that starts the sequence. */
struct FStageCueTimelineEntry
{
	/** Index into the cue list the timeline was built from. */
	int32 CueIndex = INDEX_NONE;
	/** Index into FStageCueTimeline::Sequences. */
	int32 Sequence = INDEX_NONE;
	/** Seconds after the sequence's GO when the cue starts. */
	float Start = 0.f;
	/** The cue's delay: nothing in it moves before Start + Delay. */
	float Delay = 0.f;
	/** The cue's longest time (In, Out or a feature time): how long its moves can take after the delay. */
	float Fade = 0.f;
	/** Seconds the cue plays before it ends or the next cue takes over: Delay + Fade, less when it is cut. */
	float Runs = 0.f;
	/** The next cue (a Wait) starts before this one's moves can finish; the fixtures carry on from where they are, on its timing. */
	bool bCut = false;

	float GetEnd() const { return Start + Runs; }
};

/** A GO and the Follow / Wait cues that run on from it by themselves. */
struct FStageCueTimelineSequence
{
	/** Index into FStageCueTimeline::Entries of the cue whose GO starts it. */
	int32 FirstEntry = 0;
	int32 NumEntries = 0;
	/** Seconds from the GO until its last cue ends. */
	float Length = 0.f;
};

/** The cue list laid out in time, one entry per cue in list order. */
struct FStageCueTimeline
{
	TArray<FStageCueTimelineEntry> Entries;
	TArray<FStageCueTimelineSequence> Sequences;
	/** The longest sequence's length: one scale for every sequence, so their bars compare. */
	float LongestSequence = 0.f;
};

/**
 * The cue list in time, by the rules UShowControlSubsystem plays it with (Docs/ADR/0026 §2):
 *  - A GO cue (and the first cue, which nothing comes before) starts a sequence; Back and GO TO run no chain, so a sequence is what
 *    one GO plays by itself.
 *  - FOLLOW starts when the cue before it finishes; WAIT starts its wait time after the cue before it started.
 *  - A new cue takes over a running fade (PlayCue), so a WAIT that starts before the cue before it finishes cuts that cue short.
 * Times are the cue's configured ones: a cue whose fixtures do not all move finishes sooner in playback (only changing attributes
 * fade), so FOLLOW cues after it can start earlier than shown. Pure, any thread.
 */
namespace StageCueTimeline
{
	/** The longest of the cue's In time, Out time (when set) and feature times, without the delay. */
	MODULARSCENEBUILDER_API float GetLongestTime(const FShowCue& Cue);

	/** Lays out Cues (sorted by number, as UShowControlSubsystem::GetCues keeps them). Negative or non-finite times count as 0. */
	MODULARSCENEBUILDER_API FStageCueTimeline Build(TConstArrayView<FShowCue> Cues);
}
