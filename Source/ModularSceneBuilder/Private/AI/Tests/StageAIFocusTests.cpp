// Copyright Epic Games, Inc. All Rights Reserved.

// Aiming fixtures already on the stage at the performers (STATE.md #129, Docs/ADR/0016 §8): the English and Armenian words of
// set_fixture's focus_stage control, what it leaves to other commands, the tool's wire field, and StageRigFocus::SolveStageAim for
// a placed fixture at any position and turn. The home-position parameters it writes are covered by StageCraft.History.HomePosition;
// the runner end to end by the -game run.
// Run: Scripts/Tests/RunAutomation.ps1 -Filter StageCraft.AI.FocusStage -NullRHI

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/StageAICommandParser.h"
#include "AI/StageAICommandSchema.h"
#include "Data/LightingFixtureData.h"
#include "Misc/AutomationTest.h"
#include "Placement/StageRigFocus.h"
#include "UObject/Package.h"

namespace StageAIFocusTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	/** True when Text reads as set_fixture with only the stage focus. */
	bool IsStageFocus(const TCHAR* Text, FStageAICommand* OutCommand = nullptr)
	{
		const TOptional<FStageAICommand> Command = StageAICommandParser::Parse(Text);
		if (OutCommand && Command.IsSet())
		{
			*OutCommand = *Command;
		}
		return Command.IsSet() && Command->Intent == EStageAIIntent::SetFixture && Command->FixtureSettings.Num() == 1
			&& Command->FixtureSettings[0].Control == EStageAIFixtureControl::FocusStage;
	}

	/** The beam of a fixture at Location turned by Rotation, aimed by PanTilt, points from its pivots at Target. */
	bool BeamHits(const ULightingFixtureData& Fixture, const FVector& Location, const FQuat& Rotation, const FVector2D& PanTilt, const FVector& Target)
	{
		const FVector Pivot = Location + Rotation.RotateVector(Fixture.PanPivotOffset + Fixture.TiltPivotOffset);
		return Rotation.RotateVector(StageRigFocus::BeamDirection(PanTilt.X, PanTilt.Y)).Equals((Target - Pivot).GetSafeNormal(), 1.e-4);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAIFocusStageTest, "StageCraft.AI.FocusStage", StageAIFocusTests::Flags)

bool FStageAIFocusStageTest::RunTest(const FString& Parameters)
{
	using namespace StageAIFocusTests;

	// The words people use; the stage words are the aim's, never the thing to aim.
	FStageAICommand Command;
	TestTrue(TEXT("'focus the moving heads on the stage'"), IsStageFocus(TEXT("focus the moving heads on the stage"), &Command));
	TestTrue(TEXT("... targets the moving heads, not the stage"), Command.ItemQuery.Contains(TEXT("moving")) && !Command.ItemQuery.Contains(TEXT("stage")));
	TestTrue(TEXT("'point the beams at the performers'"), IsStageFocus(TEXT("point the beams at the performers"), &Command));
	TestTrue(FString::Printf(TEXT("... targets the beams only ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("beam")) && !Command.ItemQuery.Contains(TEXT("perform")));
	TestTrue(TEXT("'aim them at the stage'"), IsStageFocus(TEXT("aim them at the stage"), &Command));
	TestTrue(TEXT("... targets the fixtures last spoken of"), Command.Target == EStageAITarget::Recent);
	TestTrue(TEXT("'refocus the movers on the band'"), IsStageFocus(TEXT("refocus the movers on the band"), &Command));
	TestFalse(FString::Printf(TEXT("... the band is where, not what ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("band")));
	TestTrue(TEXT("Armenian 'ուղղիր շարժական գլուխները բեմին'"), IsStageFocus(TEXT("ուղղիր շարժական գլուխները բեմին"), &Command));
	TestTrue(TEXT("... replies in Armenian"), Command.Language == EStageAILanguage::Armenian);

	// What it leaves alone: a question, an aim with no stage, other commands with stage words.
	TestFalse(TEXT("'how do I focus the moving heads on the stage?' is a question"), IsStageFocus(TEXT("how do I focus the moving heads on the stage?")));
	TestFalse(TEXT("'focus the camera' has no stage to aim at"), IsStageFocus(TEXT("focus the camera")));
	const TOptional<FStageAICommand> Add = StageAICommandParser::Parse(TEXT("add 2 moving heads on the stage"));
	TestTrue(TEXT("'add 2 moving heads on the stage' still adds"), Add.IsSet() && Add->Intent == EStageAIIntent::AddFixtures);
	FStageAICommand Both;
	const bool bBoth = StageAICommandParser::Parse(TEXT("point the beams at the stage and dimmer 50%")).IsSet();
	if (TestTrue(TEXT("'point the beams at the stage and dimmer 50%' parses"), bBoth))
	{
		Both = *StageAICommandParser::Parse(TEXT("point the beams at the stage and dimmer 50%"));
		TestEqual(TEXT("... the focus and the dimmer"), Both.FixtureSettings.Num(), 2);
	}

	// The tool's wire field: focus_stage needs no value (each fixture's aim is worked out from where it is).
	FStageAICommand FromTool;
	FText Error;
	TestTrue(TEXT("The tool definition lists focus_stage"), StageAICommandSchema::MakeToolDefinitionJson().Contains(TEXT("focus_stage")));
	TestTrue(TEXT("focus_stage without a value is accepted"), StageAICommandSchema::CommandFromToolInputJson(
		TEXT("{\"intent\":\"set_fixture\",\"item\":\"moving head\",\"fixture_settings\":[{\"control\":\"focus_stage\"}]}"), FromTool, Error));
	TestTrue(TEXT("... as the stage focus with no value"), FromTool.FixtureSettings.Num() == 1
		&& FromTool.FixtureSettings[0].Control == EStageAIFixtureControl::FocusStage && !FromTool.FixtureSettings[0].Value.IsSet());

	// The solver for a placed fixture: hung plain it is exactly the hang's home aim (#127); upright on the floor and turned it still
	// lands on the stage's focus point; nothing without pan / tilt or without a deck.
	ULightingFixtureData* Mover = NewObject<ULightingFixtureData>(GetTransientPackage());
	Mover->FixtureKind = EStageFixtureKind::MovingHeadBeam;
	ULightingFixtureData* Par = NewObject<ULightingFixtureData>(GetTransientPackage());
	Par->FixtureKind = EStageFixtureKind::LEDPar;
	Par->bHasPanTilt = false;
	const FBox Deck(FVector(-1000.0, -800.0, 120.0), FVector(600.0, 800.0, 120.0));

	const FVector Hung(-600.0, -200.0, 700.0);
	const FQuat PlainHang = FRotator(0.0, 0.0, 180.0).Quaternion();
	const TOptional<FVector2D> HungAim = StageRigFocus::SolveStageAim(*Mover, Hung, PlainHang, Deck);
	const StageRigFocus::FHungFocus Hang = StageRigFocus::FocusHungFixture(Mover, Hung, Deck);
	TestTrue(TEXT("Hung plain: the same aim as hanging it now"), HungAim.IsSet() && Hang.HomePanTilt.IsSet() && HungAim->Equals(*Hang.HomePanTilt, 1.e-6));
	TestTrue(TEXT("... onto the performers"), HungAim.IsSet() && BeamHits(*Mover, Hung, PlainHang, *HungAim, FVector(-200.0, -200.0, 270.0)));

	const FVector Floor(-1300.0, 300.0, 0.0);
	const TOptional<FVector2D> FloorAim = StageRigFocus::SolveStageAim(*Mover, Floor, FQuat::Identity, Deck);
	const TOptional<FVector> FloorFocus = FVector(Deck.GetCenter().X, Floor.Y, Deck.Max.Z + StageRigFocus::FocusHeight);
	TestTrue(TEXT("Upright on the floor in front: tilted up at the performers"), FloorAim.IsSet() && FloorFocus.IsSet() && BeamHits(*Mover, Floor, FQuat::Identity, *FloorAim, *FloorFocus));
	AddInfo(FString::Printf(TEXT("Hung plain %s; upright on the floor %s."), HungAim.IsSet() ? *HungAim->ToString() : TEXT("none"), FloorAim.IsSet() ? *FloorAim->ToString() : TEXT("none")));

	const FQuat Turned = FRotator(0.0, 90.0, 180.0).Quaternion();
	const TOptional<FVector2D> TurnedAim = StageRigFocus::SolveStageAim(*Mover, Hung, Turned, Deck);
	TestTrue(TEXT("Hung turned 90 degrees: pan makes up for the turn"), TurnedAim.IsSet() && BeamHits(*Mover, Hung, Turned, *TurnedAim, FVector(-200.0, -200.0, 270.0)));
	TestFalse(TEXT("A par has no pan / tilt to aim with"), StageRigFocus::SolveStageAim(*Par, Hung, PlainHang, Deck).IsSet());
	TestFalse(TEXT("No deck, no aim"), StageRigFocus::SolveStageAim(*Mover, Hung, PlainHang, FBox(ForceInit)).IsSet());
	return true;
}

// Aiming fixed lights already placed, and aiming at the audience (STATE.md #130, Docs/ADR/0016 §8): the focus_audience words and wire
// field; StageRigFocus::AimPlacedFixture turning a par onto the stage (as hanging it does, from the floor too) and a blinder at the
// audience, by the smallest turn; moving heads keep their home pan / tilt. The runner end to end (rotation writes, one undo step,
// the reply) is the -game run's.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAIFocusPlacedTest, "StageCraft.AI.FocusPlaced", StageAIFocusTests::Flags)

bool FStageAIFocusPlacedTest::RunTest(const FString& Parameters)
{
	using namespace StageAIFocusTests;
	using StageRigFocus::EPlacedAim;
	using StageRigFocus::FPlacedAim;

	// The words: the audience is where, never what.
	const auto IsAudienceFocus = [](const TCHAR* Text, FStageAICommand& OutCommand)
	{
		const TOptional<FStageAICommand> Command = StageAICommandParser::Parse(Text);
		if (Command.IsSet())
		{
			OutCommand = *Command;
		}
		return Command.IsSet() && Command->Intent == EStageAIIntent::SetFixture && Command->FixtureSettings.Num() == 1
			&& Command->FixtureSettings[0].Control == EStageAIFixtureControl::FocusAudience;
	};
	FStageAICommand Command;
	TestTrue(TEXT("'point the blinders at the audience'"), IsAudienceFocus(TEXT("point the blinders at the audience"), Command));
	TestTrue(FString::Printf(TEXT("... targets the blinders only ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("blinder")) && !Command.ItemQuery.Contains(TEXT("audience")));
	TestTrue(TEXT("'aim the pars at the crowd'"), IsAudienceFocus(TEXT("aim the pars at the crowd"), Command));
	TestFalse(FString::Printf(TEXT("... the crowd is where ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("crowd")));
	TestTrue(TEXT("'point the blinders from the stage at the audience': the audience wins"), IsAudienceFocus(TEXT("point the blinders from the stage at the audience"), Command));
	TestFalse(FString::Printf(TEXT("... neither is the target ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("stage")) || Command.ItemQuery.Contains(TEXT("audience")));
	TestTrue(TEXT("Armenian 'ուղղիր բլայնդերները հանդիսատեսին'"), IsAudienceFocus(TEXT("ուղղիր բլայնդերները հանդիսատեսին"), Command));
	TestTrue(TEXT("... replies in Armenian"), Command.Language == EStageAILanguage::Armenian);
	TestTrue(TEXT("'focus the pars on the stage' is still the stage"), IsStageFocus(TEXT("focus the pars on the stage")));
	TestFalse(TEXT("'how many people are in the audience?' is not an aim"), IsAudienceFocus(TEXT("how many people are in the audience?"), Command));

	FStageAICommand FromTool;
	FText Error;
	TestTrue(TEXT("The tool definition lists focus_audience"), StageAICommandSchema::MakeToolDefinitionJson().Contains(TEXT("focus_audience")));
	TestTrue(TEXT("focus_audience without a value is accepted"), StageAICommandSchema::CommandFromToolInputJson(
		TEXT("{\"intent\":\"set_fixture\",\"item\":\"blinder\",\"fixture_settings\":[{\"control\":\"focus_audience\"}]}"), FromTool, Error));
	TestTrue(TEXT("... as the audience focus with no value"), FromTool.FixtureSettings.Num() == 1
		&& FromTool.FixtureSettings[0].Control == EStageAIFixtureControl::FocusAudience && !FromTool.FixtureSettings[0].Value.IsSet());

	// The solver.
	const auto MakeFixture = [](EStageFixtureKind Kind, bool bPanTilt)
	{
		ULightingFixtureData* Data = NewObject<ULightingFixtureData>(GetTransientPackage());
		Data->FixtureKind = Kind;
		Data->bHasPanTilt = bPanTilt;
		return Data;
	};
	const ULightingFixtureData* Par = MakeFixture(EStageFixtureKind::LEDPar, false);
	const ULightingFixtureData* Blinder = MakeFixture(EStageFixtureKind::Blinder, false);
	const ULightingFixtureData* Mover = MakeFixture(EStageFixtureKind::MovingHeadBeam, true);
	const FBox Deck(FVector(-1000.0, -800.0, 120.0), FVector(600.0, 800.0, 120.0));
	const FBox NoDeck(ForceInit);
	const FQuat PlainHang = FRotator(0.0, 0.0, 180.0).Quaternion();
	const auto BeamOf = [](const FQuat& Rotation) { return Rotation.RotateVector(FVector::UpVector); };
	const auto Towards = [](const FVector& From, const FVector& To) { return (To - From).GetSafeNormal(); };

	// A par hung plain and re-aimed ends where hanging it focused puts it.
	const FVector Hung(-600.0, -200.0, 700.0);
	const FPlacedAim HungPar = StageRigFocus::AimPlacedFixture(Par, Hung, PlainHang, Deck, EPlacedAim::Stage);
	const FQuat HangRotation = StageRigFocus::HungRotation(Par, Hung, Deck).Quaternion();
	TestTrue(TEXT("Hung par: turned, no home aim"), HungPar.Rotation.IsSet() && !HungPar.HomePanTilt.IsSet());
	TestTrue(TEXT("... exactly as hanging it focused"), HungPar.Rotation.IsSet() && HungPar.Rotation->AngularDistance(HangRotation) < 1.e-3);
	const FPlacedAim Again = StageRigFocus::AimPlacedFixture(Par, Hung, HangRotation, Deck, EPlacedAim::Stage);
	TestTrue(TEXT("... and focusing it again leaves it"), Again.Rotation.IsSet() && Again.Rotation->AngularDistance(HangRotation) < 1.e-3);

	// A par stood on the floor at FOH turns up onto the performers.
	const FVector Foh(-2300.0, -150.0, 0.0);
	const FPlacedAim FohPar = StageRigFocus::AimPlacedFixture(Par, Foh, FQuat::Identity, Deck, EPlacedAim::Stage);
	TestTrue(TEXT("Floor par at FOH: beam on the performers"), FohPar.Rotation.IsSet()
		&& BeamOf(*FohPar.Rotation).Equals(Towards(Foh, FVector(-200.0, -150.0, 270.0)), 1.e-4));

	// The smallest turn: the axis it turns about stays put, so a par on a side truss (turned 90 degrees) stays square to it.
	const FQuat SideHang = FRotator(0.0, 90.0, 180.0).Quaternion();
	const FVector Side(-200.0, -900.0, 700.0);
	const FPlacedAim SidePar = StageRigFocus::AimPlacedFixture(Par, Side, SideHang, Deck, EPlacedAim::Stage);
	const FVector Focus(-200.0, -800.0, 270.0);
	const FVector Axis = FVector::CrossProduct(BeamOf(SideHang), Towards(Side, Focus)).GetSafeNormal();
	TestTrue(TEXT("Side-truss par: beam on its focus"), SidePar.Rotation.IsSet() && BeamOf(*SidePar.Rotation).Equals(Towards(Side, Focus), 1.e-4));
	TestTrue(TEXT("... turned about one axis only"), SidePar.Rotation.IsSet() && SidePar.Rotation->RotateVector(SideHang.UnrotateVector(Axis)).Equals(Axis, 1.e-4));

	// Blinders face the audience, not the stage; a moving head is aimed by its home position either way.
	TestFalse(TEXT("A blinder is not turned to the stage"), StageRigFocus::AimPlacedFixture(Blinder, Hung, PlainHang, Deck, EPlacedAim::Stage).Rotation.IsSet());
	const FVector FloorBlinder(-200.0, 300.0, 120.0);
	const FPlacedAim AtAudience = StageRigFocus::AimPlacedFixture(Blinder, FloorBlinder, FQuat::Identity, Deck, EPlacedAim::Audience);
	TestTrue(TEXT("A blinder on the deck faces the audience"), AtAudience.Rotation.IsSet()
		&& BeamOf(*AtAudience.Rotation).Equals(Towards(FloorBlinder, StageRigFocus::FindAudiencePoint(FloorBlinder, Deck)), 1.e-4));
	TestTrue(TEXT("... with no deck too"), StageRigFocus::AimPlacedFixture(Blinder, FloorBlinder, FQuat::Identity, NoDeck, EPlacedAim::Audience).Rotation.IsSet());
	TestTrue(TEXT("A par named for the audience is turned too"), StageRigFocus::AimPlacedFixture(Par, Hung, PlainHang, Deck, EPlacedAim::Audience).Rotation.IsSet());

	const FPlacedAim MoverAudience = StageRigFocus::AimPlacedFixture(Mover, Hung, PlainHang, Deck, EPlacedAim::Audience);
	TestTrue(TEXT("A moving head at the audience: home pan / tilt, body kept"), MoverAudience.HomePanTilt.IsSet() && !MoverAudience.Rotation.IsSet());
	const FVector Pivot = Hung + PlainHang.RotateVector(Mover->PanPivotOffset + Mover->TiltPivotOffset);
	TestTrue(TEXT("... onto the audience point"), MoverAudience.HomePanTilt.IsSet()
		&& BeamHits(*Mover, Hung, PlainHang, *MoverAudience.HomePanTilt, StageRigFocus::FindAudiencePoint(Pivot, Deck)));
	const FPlacedAim MoverStage = StageRigFocus::AimPlacedFixture(Mover, Hung, PlainHang, Deck, EPlacedAim::Stage);
	const TOptional<FVector2D> Solved = StageRigFocus::SolveStageAim(*Mover, Hung, PlainHang, Deck);
	TestTrue(TEXT("A moving head at the stage: SolveStageAim (#129)"), MoverStage.HomePanTilt.IsSet() && Solved.IsSet() && MoverStage.HomePanTilt->Equals(*Solved, 1.e-6) && !MoverStage.Rotation.IsSet());

	TestFalse(TEXT("No deck: a par is not turned to the stage"), StageRigFocus::AimPlacedFixture(Par, Hung, PlainHang, NoDeck, EPlacedAim::Stage).Rotation.IsSet());
	TestFalse(TEXT("Not a fixture: nothing"), StageRigFocus::AimPlacedFixture(nullptr, Hung, PlainHang, Deck, EPlacedAim::Audience).Rotation.IsSet());
	AddInfo(FString::Printf(TEXT("Hung par %s; FOH floor par %s; deck blinder %s."), HungPar.Rotation.IsSet() ? *HungPar.Rotation->Rotator().ToString() : TEXT("none"),
		FohPar.Rotation.IsSet() ? *FohPar.Rotation->Rotator().ToString() : TEXT("none"), AtAudience.Rotation.IsSet() ? *AtAudience.Rotation->Rotator().ToString() : TEXT("none")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
