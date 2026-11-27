// Copyright Epic Games, Inc. All Rights Reserved.

#include "Show/StageCueTimeline.h"

namespace StageCueTimeline
{
	namespace
	{
		/** Cue times come from files and undo steps; the list is sanitized, but the layout must not go backwards on a bad value. */
		float Seconds(float Value)
		{
			return FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f;
		}
	}

	float GetLongestTime(const FShowCue& Cue)
	{
		float Longest = Seconds(Cue.FadeTime);
		if (Cue.Timing.bHasOutTime)
		{
			Longest = FMath::Max(Longest, Seconds(Cue.Timing.OutTime));
		}
		for (const TPair<EStagePaletteKind, float>& Feature : Cue.Timing.FeatureTimes)
		{
			Longest = FMath::Max(Longest, Seconds(Feature.Value));
		}
		return Longest;
	}

	FStageCueTimeline Build(TConstArrayView<FShowCue> Cues)
	{
		FStageCueTimeline Timeline;
		Timeline.Entries.Reserve(Cues.Num());
		for (int32 Index = 0; Index < Cues.Num(); ++Index)
		{
			const FShowCue& Cue = Cues[Index];
			FStageCueTimelineEntry Entry;
			Entry.CueIndex = Index;
			Entry.Delay = Seconds(Cue.Timing.Delay);
			Entry.Fade = GetLongestTime(Cue);
			Entry.Runs = Entry.Delay + Entry.Fade;

			// The first cue has nothing before it to follow or wait on: playing it takes a GO, whatever its trigger says.
			if (Index == 0 || Cue.Timing.Trigger == EStageCueTrigger::Go)
			{
				FStageCueTimelineSequence& Sequence = Timeline.Sequences.AddDefaulted_GetRef();
				Sequence.FirstEntry = Timeline.Entries.Num();
			}
			else
			{
				FStageCueTimelineEntry& Previous = Timeline.Entries.Last();
				if (Cue.Timing.Trigger == EStageCueTrigger::Follow)
				{
					Entry.Start = Previous.GetEnd();
				}
				else
				{
					Entry.Start = Previous.Start + Seconds(Cue.Timing.WaitTime);
					if (Entry.Start < Previous.GetEnd() - KINDA_SMALL_NUMBER)
					{
						Previous.bCut = true;
						Previous.Runs = Entry.Start - Previous.Start;
					}
				}
			}
			Entry.Sequence = Timeline.Sequences.Num() - 1;
			Timeline.Entries.Add(Entry);
		}

		// Lengths only once every cut is known: a Wait shortens the cue before it after that cue was laid out.
		for (const FStageCueTimelineEntry& Entry : Timeline.Entries)
		{
			FStageCueTimelineSequence& Sequence = Timeline.Sequences[Entry.Sequence];
			++Sequence.NumEntries;
			Sequence.Length = FMath::Max(Sequence.Length, Entry.GetEnd());
			Timeline.LongestSequence = FMath::Max(Timeline.LongestSequence, Sequence.Length);
		}
		return Timeline;
	}
}
