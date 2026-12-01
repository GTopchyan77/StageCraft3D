// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AI/StageAITypes.h"
#include "Player/ModularPlayerController.h"

/**
 * Runs one validated action command of the AI assistant through a player's public request API (Docs/ADR/0016-ai-assistant.md
 * §2.2): fixtures through RequestBuildPlan, cues through RequestStoreCue / RequestGoToCue / RequestCueGo / RequestCueBack, the
 * environment through RequestSetEnvironment, reports through RequestExport*, history through RequestUndo / RequestRedo, targeted
 * edits through RequestDeleteItems / RequestMoveItems / RequestReplaceItems and stage shapes through RequestBuildPlan
 * (Docs/ADR/0018 §6). It holds no rules: the controller's requests and the GameMode decide, and a refusal they report is quoted
 * back in the outcome.
 *
 * Adding fixtures, replacing items and building shapes are asynchronous: the outcome is Pending, the items' assets stream through
 * UStageAICommandSubsystem::RequestItemAssets, and the result arrives with FinishPendingAction. Game thread only.
 */
/**
 * What holds moving heads' pan or tilt above their home look (Docs/ADR/0025 §2), so a new home aim does not show yet. Two
 * independent facts, not one state: the programmer can hold over a playing cue, and only CLEAR lets go of the programmer.
 */
struct FStageHomeAimHold
{
	/** The programmer holds pan or tilt (CLEAR lets go). */
	bool bProgrammer = false;
	/** The playing cue or a playback fader holds pan or tilt (under the programmer included: it still holds after CLEAR). */
	bool bCue = false;

	bool IsHeld() const { return bProgrammer || bCue; }
};

namespace StageAICommandRunner
{
	FStageAIActionOutcome Run(AModularPlayerController& Controller, const FStageAICommand& Command);

	/** What holds these fixtures' pan or tilt over their home look now, read from Show's output mix. Game thread. */
	FStageHomeAimHold FindHomeAimHold(const class UShowControlSubsystem& Show, TConstArrayView<class ALightingFixtureActor*> Fixtures);

	/** The reply's note on a new home aim that does not show yet, and when it will; empty when nothing holds. */
	FText DescribeHomeAimHold(const FStageHomeAimHold& Hold, EStageAILanguage Language);
}
