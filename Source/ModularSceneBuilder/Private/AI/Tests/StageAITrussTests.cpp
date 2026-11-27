// Copyright Epic Games, Inc. All Rights Reserved.

// Fixtures the assistant hangs on a truss run already on the stage (Docs/ADR/0016-ai-assistant.md §8): the local grammar's
// mount words, the online tool's mount field, the proposal card's wording, and the pure spot layout (free spots along a run's
// bottom chord, clear of the fixtures already hanging, spread evenly). Pure; the runner's world side is checked in -game runs.
// Run: UnrealEditor-Cmd <project> -ExecCmds="Automation RunTests StageCraft.AI.TrussHang; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/StageAIArmenian.h"
#include "AI/StageAICommandParser.h"
#include "AI/StageAICommandSchema.h"
#include "AI/StageAIToolCatalogue.h"
#include "Placement/StageRigFocus.h"
#include "Algo/AllOf.h"
#include "Data/LightingFixtureData.h"
#include "UObject/Package.h"
#include "Misc/AutomationTest.h"

namespace StageAITrussTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	FString MountName(EStageAIFixtureMount Mount)
	{
		switch (Mount)
		{
		case EStageAIFixtureMount::Floor:		return TEXT("floor");
		case EStageAIFixtureMount::Truss:		return TEXT("truss");
		case EStageAIFixtureMount::FrontTruss:	return TEXT("front truss");
		case EStageAIFixtureMount::BackTruss:	return TEXT("back truss");
		case EStageAIFixtureMount::MiddleTruss:	return TEXT("middle truss");
		default:								return TEXT("?");
		}
	}

	/** "add_fixtures 4 'pars' truss", or "none". */
	FString Describe(const TCHAR* Prompt)
	{
		const TOptional<FStageAICommand> Command = StageAICommandParser::Parse(Prompt);
		if (!Command.IsSet())
		{
			return TEXT("none");
		}
		return FString::Printf(TEXT("%s %d '%s' %s"), *StageAICommandSchema::GetIntentName(Command->Intent), Command->Count.Get(1), *Command->ItemQuery,
			Command->Mount == EStageAIFixtureMount::NumberedTruss ? *FString::Printf(TEXT("truss run %d"), Command->TrussRun) : *MountName(Command->Mount));
	}

	/** The Y of each spot, for compact comparisons. */
	FString Ys(TConstArrayView<FVector> Spots)
	{
		TArray<FString> Parts;
		for (const FVector& Spot : Spots)
		{
			Parts.Add(FString::Printf(TEXT("%.0f"), Spot.Y));
		}
		return FString::Join(Parts, TEXT(" "));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAITrussHangTest, "StageCraft.AI.TrussHang", StageAITrussTests::Flags)

bool FStageAITrussHangTest::RunTest(const FString& Parameters)
{
	using namespace StageAITrussTests;

	AddInfo(TEXT("Grammar: where the new fixtures go, and the words that say so are not part of the fixture's name."));
	TestEqual(TEXT("Hang on the truss"), Describe(TEXT("hang 4 pars on the truss")), FString(TEXT("add_fixtures 4 'pars' truss")));
	TestEqual(TEXT("Add ... to the truss"), Describe(TEXT("add 2 moving head spots to the truss")), FString(TEXT("add_fixtures 2 'moving head spots' truss")));
	TestEqual(TEXT("Hanging alone means the truss"), Describe(TEXT("hang 3 washes")), FString(TEXT("add_fixtures 3 'washes' truss")));
	TestEqual(TEXT("Back truss"), Describe(TEXT("add 2 spots on the back truss")), FString(TEXT("add_fixtures 2 'spots' back truss")));
	TestEqual(TEXT("Upstage truss"), Describe(TEXT("put 6 pars on the upstage truss")), FString(TEXT("add_fixtures 6 'pars' back truss")));
	TestEqual(TEXT("Front truss"), Describe(TEXT("hang 4 beams from the front truss")), FString(TEXT("add_fixtures 4 'beams' front truss")));
	TestEqual(TEXT("Plain add stays on the floor"), Describe(TEXT("add 4 pars")), FString(TEXT("add_fixtures 4 'pars' floor")));
	TestEqual(TEXT("Hang ... on the floor stays on the floor"), Describe(TEXT("hang 2 pars on the floor")), FString(TEXT("add_fixtures 2 'pars' floor")));
	TestEqual(TEXT("Front without truss is the floor row (as before)"), Describe(TEXT("add 2 pars in front")), FString(TEXT("add_fixtures 2 'pars' floor")));
	{
		const TOptional<FStageAICommand> Armenian = StageAICommandParser::Parse(TEXT("կախիր 4 լույս ֆերմայից"));
		TestTrue(TEXT("Armenian: hang on the truss"), Armenian.IsSet() && Armenian->Intent == EStageAIIntent::AddFixtures && Armenian->Count.Get(1) == 4
			&& Armenian->Mount == EStageAIFixtureMount::Truss && Armenian->Language == EStageAILanguage::Armenian);
		// Which run, in Armenian; the run words must not reach the fixture query ("light", not "light հետևի").
		TestEqual(TEXT("Armenian: back truss"), Describe(TEXT("կախիր 2 լույս հետևի ֆերմայից")), FString(TEXT("add_fixtures 2 'light' back truss")));
		TestEqual(TEXT("Armenian: front truss"), Describe(TEXT("կախիր 3 սփոթ առջևի ֆերմայից")), FString(TEXT("add_fixtures 3 'spot' front truss")));
		TestEqual(TEXT("Armenian: colloquial front"), Describe(TEXT("ավելացրու 2 փար առաջի ֆերմային")), FString(TEXT("add_fixtures 2 'par' front truss")));
		TestEqual(TEXT("Armenian: back, the other spelling of և"), Describe(TEXT("կախիր 2 փար հետեւի ֆերմայից")), FString(TEXT("add_fixtures 2 'par' back truss")));
		TestEqual(TEXT("Armenian: follow is not back"), StageAIArmenian::TranslateToGrammar(TEXT("լույսերը հետևեն երաժշտությանը")).Contains(TEXT("back")), false);
		TestEqual(TEXT("Armenian: hang alone means the truss"),Describe(TEXT("կախիր 4 փար")), FString(TEXT("add_fixtures 4 'par' truss")));
		TestEqual(TEXT("Armenian: a plain add stays on the floor"), Describe(TEXT("ավելացրու 2 փար")), FString(TEXT("add_fixtures 2 'par' floor")));
	}
	{
		const TArray<FStageAICommand> Steps = StageAICommandParser::ParsePlan(TEXT("hang 4 pars on the truss and make them blue"));
		TestTrue(TEXT("Multi-step: the hung add stays one step, then the colour"), Steps.Num() == 2 && Steps[0].Intent == EStageAIIntent::AddFixtures
			&& Steps[0].Mount == EStageAIFixtureMount::Truss && Steps[1].Intent == EStageAIIntent::SetFixture);
	}

	AddInfo(TEXT("Online tool: the mount field, validated at the trust boundary."));
	{
		FStageAICommand Command;
		FText Error;
		TestTrue(TEXT("mount back_truss reads"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"count\":3,\"item\":\"spot\",\"mount\":\"back_truss\"}"), Command, Error)
			&& Command.Mount == EStageAIFixtureMount::BackTruss && Command.Count.Get(0) == 3);
		FStageAICommand Default;
		TestTrue(TEXT("no mount is the floor"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"item\":\"spot\"}"), Default, Error)
			&& Default.Mount == EStageAIFixtureMount::Floor);
		FStageAICommand Unknown;
		TestFalse(TEXT("an unknown mount is refused"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"mount\":\"ceiling\"}"), Unknown, Error));
		TestTrue(TEXT("... saying what it can be"), Error.ToString().Contains(TEXT("front truss")));
		TestTrue(TEXT("The tool definition offers the field"), StageAICommandSchema::MakeToolDefinitionJson().Contains(TEXT("\"front_truss\"")));
	}

	AddInfo(TEXT("Proposal card: APPLY is agreed to knowing where they hang."));
	{
		FStageAICommand Command = StageAICommandParser::Parse(TEXT("add 2 spots on the back truss")).Get(FStageAICommand());
		TestEqual(TEXT("English card"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::English).ToString(), FString(TEXT("Add 2 spots on the back truss")));
		Command.Mount = EStageAIFixtureMount::Floor;
		TestEqual(TEXT("Floor card unchanged"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::English).ToString(), FString(TEXT("Add 2 spots")));
		Command.Mount = EStageAIFixtureMount::Truss;
		TestEqual(TEXT("Armenian card"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::Armenian).ToString(), FString(TEXT("Ավելացնել 2 spots ֆերմայի վրա")));
	}

	AddInfo(TEXT("Spots: the Concert stage's front truss, 16 m along Y at 7 m, with five Beams already hung every 3 m."));
	const TArray<FVector> Front = { FVector(-600.0, -800.0, 700.0), FVector(-600.0, 800.0, 700.0) };
	const TArray<FVector> Beams = { FVector(-600.0, -600.0, 700.0), FVector(-600.0, -300.0, 700.0), FVector(-600.0, 0.0, 700.0),
		FVector(-600.0, 300.0, 700.0), FVector(-600.0, 600.0, 700.0) };
	const TArray<FVector> Empty = StageAICommandParser::FindFreeTrussSpots(Front, false, {});
	TestEqual(TEXT("An empty run: a spot every 50 cm, both ends included"), Empty.Num(), 33);
	const TArray<FVector> Free = StageAICommandParser::FindFreeTrussSpots(Front, false, Beams);
	TestEqual(TEXT("Each Beam takes its spot and the two beside it"), Free.Num(), 18);
	TestEqual(TEXT("... the free spots, in order"), Ys(Free),
		FString(TEXT("-800 -750 -700 -500 -450 -400 -200 -150 -100 100 150 200 400 450 500 700 750 800")));
	TestTrue(TEXT("... on the chord's height"), Algo::AllOf(Free, [](const FVector& Spot) { return Spot.X == -600.0 && Spot.Z == 700.0; }));
	TestEqual(TEXT("Four pars spread evenly between the Beams"), Ys(StageAICommandParser::SpreadOverSpots(Free, 4)), FString(TEXT("-700 -200 200 700")));
	TestEqual(TEXT("All of them when asked for all"), StageAICommandParser::SpreadOverSpots(Free, 18).Num(), 18);
	TestEqual(TEXT("More than there is room for: none"), StageAICommandParser::SpreadOverSpots(Free, 19).Num(), 0);
	TestEqual(TEXT("Zero: none"), StageAICommandParser::SpreadOverSpots(Free, 0).Num(), 0);

	// A fixture on the floor under the truss is not on it.
	const TArray<FVector> Floor = { FVector(-600.0, 0.0, 0.0) };
	TestEqual(TEXT("A fixture far below does not take a spot"), StageAICommandParser::FindFreeTrussSpots(Front, false, Floor).Num(), 33);

	// A closed 2 x 2 m square: 16 spots round it, the start not counted twice, and the corners kept.
	const TArray<FVector> Square = { FVector(0.0, 0.0, 600.0), FVector(200.0, 0.0, 600.0), FVector(200.0, 200.0, 600.0), FVector(0.0, 200.0, 600.0) };
	const TArray<FVector> Round = StageAICommandParser::FindFreeTrussSpots(Square, true, {});
	TestEqual(TEXT("Closed run: perimeter / 50 spots"), Round.Num(), 16);
	TestTrue(TEXT("... the corners among them"), Round.ContainsByPredicate([](const FVector& Spot) { return Spot.Equals(FVector(200.0, 200.0, 600.0)); }));
	TestEqual(TEXT("Open square path: one more spot at the far end"), StageAICommandParser::FindFreeTrussSpots(Square, false, {}).Num(), 13);

	TestEqual(TEXT("A run of one point has no spots"), StageAICommandParser::FindFreeTrussSpots({ FVector::ZeroVector }, false, {}).Num(), 0);

	AddInfo(TEXT("Focus: fixed lights hung on the front and back truss aim at the performers (deck 120 cm high, X -1000..500, Y -800..800)."));
	{
		const FBox Stage(FVector(-1000.0, -800.0, 0.0), FVector(500.0, 800.0, 120.0));
		const FVector FrontSpot(-600.0, -700.0, 700.0);
		const TOptional<FVector> FrontFocus = StageRigFocus::FindFocusPoint(FrontSpot, Stage);
		TestTrue(TEXT("Front truss: focused at the stage's depth centre, its own Y, a face above the deck"),
			FrontFocus.IsSet() && FrontFocus->Equals(FVector(-250.0, -700.0, 270.0)));
		TestTrue(TEXT("Back truss: the same depth centre, so it back-lights the same performers"),
			StageRigFocus::FindFocusPoint(FVector(400.0, 400.0, 700.0), Stage).Get(FVector::ZeroVector).Equals(FVector(-250.0, 400.0, 270.0)));
		TestTrue(TEXT("Wider than the stage: Y kept within it"),
			StageRigFocus::FindFocusPoint(FVector(-600.0, -1200.0, 700.0), Stage).Get(FVector::ZeroVector).Equals(FVector(-250.0, -800.0, 270.0)));
		TestFalse(TEXT("No deck: nothing to focus on"), StageRigFocus::FindFocusPoint(FrontSpot, FBox(ForceInit)).IsSet());
		TestFalse(TEXT("Hung below the focus: nothing to aim down at"), StageRigFocus::FindFocusPoint(FVector(-600.0, 0.0, 200.0), Stage).IsSet());

		// The beam is the fixture's local +Z.
		const FRotator FrontAim = StageRigFocus::AimHungFixture(FrontSpot, *FrontFocus);
		const FVector Beam = FrontAim.RotateVector(FVector::UpVector);
		TestTrue(TEXT("Aimed: the beam points at the focus"), Beam.Equals((*FrontFocus - FrontSpot).GetSafeNormal(), 1.e-4));
		TestTrue(TEXT("... tilted upstage, about 39 degrees from straight down"),
			FMath::IsNearlyEqual(FMath::RadiansToDegrees(FMath::Acos(-Beam.Z)), 39.15, 0.05) && Beam.X > 0.0);
		TestTrue(TEXT("... tilting about the truss: the fixture's Y stays along the run"), FrontAim.RotateVector(FVector::RightVector).Equals(FVector(0.0, -1.0, 0.0), 1.e-4));

		const FRotator Straight = StageRigFocus::AimHungFixture(FrontSpot, FVector(-600.0, -700.0, 0.0));
		TestTrue(TEXT("Straight below: the plain hung rotation"), Straight.Quaternion().Equals(FRotator(0.0, 0.0, 180.0).Quaternion(), 1.e-4));
		TestTrue(TEXT("A target above is not aimed at: the plain hung rotation"),
			StageRigFocus::AimHungFixture(FrontSpot, FVector(0.0, 0.0, 900.0)).Quaternion().Equals(FRotator(0.0, 0.0, 180.0).Quaternion(), 1.e-4));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAITrussNamedRunTest, "StageCraft.AI.TrussNamedRun", StageAITrussTests::Flags)

bool FStageAITrussNamedRunTest::RunTest(const FString& Parameters)
{
	using namespace StageAITrussTests;

	AddInfo(TEXT("Grammar: a run named by place or number; the run's words and number are neither the count nor the fixture's name."));
	TestEqual(TEXT("Middle truss"), Describe(TEXT("hang 2 pars on the middle truss")), FString(TEXT("add_fixtures 2 'pars' middle truss")));
	TestEqual(TEXT("Centre truss"), Describe(TEXT("add 4 spots to the centre truss")), FString(TEXT("add_fixtures 4 'spots' middle truss")));
	TestEqual(TEXT("Truss 2"), Describe(TEXT("hang 4 pars on truss 2")), FString(TEXT("add_fixtures 4 'pars' truss run 2")));
	TestEqual(TEXT("Truss run 3, no count"), Describe(TEXT("hang pars on truss run 3")), FString(TEXT("add_fixtures 1 'pars' truss run 3")));
	TestEqual(TEXT("Truss number two"), Describe(TEXT("add 3 washes to truss number two")), FString(TEXT("add_fixtures 3 'washes' truss run 2")));
	TestEqual(TEXT("Second truss"), Describe(TEXT("hang 6 pars on the second truss")), FString(TEXT("add_fixtures 6 'pars' truss run 2")));
	TestEqual(TEXT("3rd truss"), Describe(TEXT("hang 2 profiles on the 3rd truss")), FString(TEXT("add_fixtures 2 'profiles' truss run 3")));
	TestEqual(TEXT("First truss is run 1"), Describe(TEXT("hang 2 beams on the first truss")), FString(TEXT("add_fixtures 2 'beams' truss run 1")));
	TestEqual(TEXT("Plain truss unchanged"), Describe(TEXT("hang 4 pars on the truss")), FString(TEXT("add_fixtures 4 'pars' truss")));
	TestEqual(TEXT("Back still wins over middle words elsewhere"), Describe(TEXT("hang 2 pars on the back truss")), FString(TEXT("add_fixtures 2 'pars' back truss")));
	TestEqual(TEXT("Armenian: middle truss"), Describe(TEXT("կախիր 2 փար միջին ֆերմայից")), FString(TEXT("add_fixtures 2 'par' middle truss")));
	TestEqual(TEXT("Armenian: second truss"), Describe(TEXT("կախիր 4 փար երկրորդ ֆերմայից")), FString(TEXT("add_fixtures 4 'par' truss run 2")));
	TestEqual(TEXT("Armenian: hang 2 from the truss stays a count"), Describe(TEXT("կախիր 2 ֆերմայից")), FString(TEXT("add_fixtures 2 '' truss")));
	TestEqual(TEXT("Truss 0 is not a run"), Describe(TEXT("hang pars on truss 0")).Contains(TEXT("truss run")), false);

	AddInfo(TEXT("Which runs, front (downstage) first, in the order to try."));
	const auto Runs = [](EStageAIFixtureMount Mount, int32 Number, int32 Count)
	{
		TArray<FString> Parts;
		for (const int32 Index : StageAICommandParser::ChooseTrussRuns(Mount, Number, Count))
		{
			Parts.Add(FString::FromInt(Index));
		}
		return FString::Join(Parts, TEXT(" "));
	};
	TestEqual(TEXT("The truss: every run, front first"), Runs(EStageAIFixtureMount::Truss, 0, 3), FString(TEXT("0 1 2")));
	TestEqual(TEXT("Front"), Runs(EStageAIFixtureMount::FrontTruss, 0, 3), FString(TEXT("0")));
	TestEqual(TEXT("Back"), Runs(EStageAIFixtureMount::BackTruss, 0, 3), FString(TEXT("2")));
	TestEqual(TEXT("Middle of three"), Runs(EStageAIFixtureMount::MiddleTruss, 0, 3), FString(TEXT("1")));
	TestEqual(TEXT("Middle of five"), Runs(EStageAIFixtureMount::MiddleTruss, 0, 5), FString(TEXT("2")));
	TestEqual(TEXT("Middle of one: the only run"), Runs(EStageAIFixtureMount::MiddleTruss, 0, 1), FString(TEXT("0")));
	TestEqual(TEXT("Middle of four: none (two are equally central)"), Runs(EStageAIFixtureMount::MiddleTruss, 0, 4), FString());
	TestEqual(TEXT("Middle of two: none"), Runs(EStageAIFixtureMount::MiddleTruss, 0, 2), FString());
	TestEqual(TEXT("Run 2 of 4"), Runs(EStageAIFixtureMount::NumberedTruss, 2, 4), FString(TEXT("1")));
	TestEqual(TEXT("Run 4 of 4 is the back"), Runs(EStageAIFixtureMount::NumberedTruss, 4, 4), FString(TEXT("3")));
	TestEqual(TEXT("Run 5 of 4: none"), Runs(EStageAIFixtureMount::NumberedTruss, 5, 4), FString());
	TestEqual(TEXT("Run 0: none"), Runs(EStageAIFixtureMount::NumberedTruss, 0, 4), FString());
	TestEqual(TEXT("No runs: none"), Runs(EStageAIFixtureMount::Truss, 0, 0), FString());
	TestEqual(TEXT("The floor: none"), Runs(EStageAIFixtureMount::Floor, 0, 3), FString());

	AddInfo(TEXT("Online tool: middle_truss, and truss_run with its number, validated at the trust boundary."));
	{
		FText Error;
		FStageAICommand Middle;
		TestTrue(TEXT("mount middle_truss reads"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"count\":2,\"item\":\"par\",\"mount\":\"middle_truss\"}"), Middle, Error)
			&& Middle.Mount == EStageAIFixtureMount::MiddleTruss && StageAICommandSchema::Validate(Middle, Error));
		FStageAICommand Numbered;
		TestTrue(TEXT("mount truss_run with truss_run 3 reads"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"item\":\"par\",\"mount\":\"truss_run\",\"truss_run\":3}"), Numbered, Error)
			&& Numbered.Mount == EStageAIFixtureMount::NumberedTruss && Numbered.TrussRun == 3 && StageAICommandSchema::Validate(Numbered, Error));
		FStageAICommand Stray;
		TestFalse(TEXT("truss_run without mount truss_run is refused"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"mount\":\"front_truss\",\"truss_run\":2}"), Stray, Error));
		FStageAICommand Fraction;
		TestFalse(TEXT("a fractional run is refused"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"mount\":\"truss_run\",\"truss_run\":2.5}"), Fraction, Error));
		FStageAICommand NoNumber;
		TestFalse(TEXT("mount truss_run without a number is refused"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"mount\":\"truss_run\"}"), NoNumber, Error));
		FStageAICommand TooFar;
		TestFalse(TEXT("truss_run 51 is beyond MaxTrussRunNumber"), StageAICommandSchema::CommandFromToolInputJson(TEXT("{\"intent\":\"add_fixtures\",\"mount\":\"truss_run\",\"truss_run\":51}"), TooFar, Error));
		TestTrue(TEXT("... saying the range"), Error.ToString().Contains(TEXT("1 to 50")));
		FStageAICommand Local = StageAICommandParser::Parse(TEXT("hang pars on truss 99")).Get(FStageAICommand());
		TestFalse(TEXT("The grammar's truss 99 is refused the same way"), StageAICommandSchema::Validate(Local, Error));
		TestTrue(TEXT("The tool definition offers both"), StageAICommandSchema::MakeToolDefinitionJson().Contains(TEXT("\"middle_truss\""))
			&& StageAICommandSchema::MakeToolDefinitionJson().Contains(TEXT("\"truss_run\"")));
	}

	AddInfo(TEXT("Proposal card: the named run."));
	{
		FStageAICommand Command = StageAICommandParser::Parse(TEXT("hang 2 pars on the middle truss")).Get(FStageAICommand());
		TestEqual(TEXT("Middle, English"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::English).ToString(), FString(TEXT("Add 2 pars on the middle truss")));
		TestEqual(TEXT("Middle, Armenian"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::Armenian).ToString(), FString(TEXT("Ավելացնել 2 pars միջին ֆերմայի վրա")));
		Command = StageAICommandParser::Parse(TEXT("hang 4 pars on truss 2")).Get(FStageAICommand());
		TestEqual(TEXT("Numbered, English"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::English).ToString(), FString(TEXT("Add 4 pars on truss run 2 from the front")));
		TestEqual(TEXT("Numbered, Armenian"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::Armenian).ToString(), FString(TEXT("Ավելացնել 4 pars առջևից 2-րդ ֆերմայի վրա")));
		Command.TrussRun = 1;
		TestEqual(TEXT("Run 1, Armenian ordinal"), StageAIToolCatalogue::DescribeStep(Command, EStageAILanguage::Armenian).ToString(), FString(TEXT("Ավելացնել 4 pars առջևից 1-ին ֆերմայի վրա")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAITrussBlindersTest, "StageCraft.AI.TrussBlinders", StageAITrussTests::Flags)

bool FStageAITrussBlindersTest::RunTest(const FString& Parameters)
{
	// Hung blinders face the audience (StageRigFocus, STATE.md #124); the Concert stage: deck X -1000..500, top 120, truss at 7 m.
	const auto MakeFixture = [](EStageFixtureKind Kind, bool bPanTilt)
	{
		ULightingFixtureData* Fixture = NewObject<ULightingFixtureData>(GetTransientPackage());
		Fixture->FixtureKind = Kind;
		Fixture->bHasPanTilt = bPanTilt;
		return Fixture;
	};
	const ULightingFixtureData* Blinder = MakeFixture(EStageFixtureKind::Blinder, false);
	const ULightingFixtureData* Par = MakeFixture(EStageFixtureKind::LEDPar, false);
	const ULightingFixtureData* Strobe = MakeFixture(EStageFixtureKind::Strobe, false);
	const ULightingFixtureData* MovingBlinder = MakeFixture(EStageFixtureKind::Blinder, true);

	TestTrue(TEXT("A blinder is aimed at the audience"), StageRigFocus::IsAimedAtAudience(Blinder));
	TestFalse(TEXT("... not at the stage"), StageRigFocus::IsFocusedAtStage(Blinder));
	TestFalse(TEXT("A par is not"), StageRigFocus::IsAimedAtAudience(Par));
	TestFalse(TEXT("A strobe is not (the designer turns it)"), StageRigFocus::IsAimedAtAudience(Strobe));
	TestFalse(TEXT("A blinder with pan / tilt is aimed by them"), StageRigFocus::IsAimedAtAudience(MovingBlinder));
	TestFalse(TEXT("Null is not"), StageRigFocus::IsAimedAtAudience(nullptr));

	const FBox Stage(FVector(-1000.0, -800.0, 0.0), FVector(500.0, 800.0, 120.0));
	const FVector Front(-600.0, -450.0, 700.0);
	TestTrue(TEXT("Audience point: 10 m in front of the deck's front edge, its own Y, standing eye height"),
		StageRigFocus::FindAudiencePoint(Front, Stage).Equals(FVector(-2000.0, -450.0, 170.0)));
	TestTrue(TEXT("Hung over the audience: further out from itself"),
		StageRigFocus::FindAudiencePoint(FVector(-1500.0, 0.0, 700.0), Stage).Equals(FVector(-2500.0, 0.0, 170.0)));
	TestTrue(TEXT("No deck: downstage of the blinder itself"),
		StageRigFocus::FindAudiencePoint(Front, FBox(ForceInit)).Equals(FVector(-1600.0, -450.0, 170.0)));

	const StageRigFocus::FHungFocus Aimed = StageRigFocus::FocusHungFixture(Blinder, Front, Stage);
	const FVector Beam = Aimed.Rotation.RotateVector(FVector::UpVector);
	TestTrue(TEXT("Hung blinder: aimed at the audience"), Aimed.Aim == StageRigFocus::EHungAim::Audience
		&& Beam.Equals(FVector(-1400.0, 0.0, -530.0).GetSafeNormal(), 1.e-4));
	TestTrue(TEXT("... about 21 degrees below level"), FMath::IsNearlyEqual(FMath::RadiansToDegrees(FMath::Asin(-Beam.Z)), 20.73, 0.05));
	TestTrue(TEXT("... its Y still along the truss"), Aimed.Rotation.RotateVector(FVector::RightVector).Equals(FVector(0.0, -1.0, 0.0), 1.e-4));
	TestTrue(TEXT("Without a deck it still faces the audience"), StageRigFocus::FocusHungFixture(Blinder, Front, FBox(ForceInit)).Aim == StageRigFocus::EHungAim::Audience);
	TestTrue(TEXT("Hung below eye height: nothing to aim down at, straight"),
		StageRigFocus::FocusHungFixture(Blinder, FVector(-600.0, 0.0, 150.0), Stage).Aim == StageRigFocus::EHungAim::Straight);
	TestTrue(TEXT("A par still focuses on the stage"), StageRigFocus::FocusHungFixture(Par, Front, Stage).Aim == StageRigFocus::EHungAim::Stage);
	TestTrue(TEXT("A par without a deck hangs straight"), StageRigFocus::FocusHungFixture(Par, Front, FBox(ForceInit)).Aim == StageRigFocus::EHungAim::Straight);
	const StageRigFocus::FHungFocus StrobeHang = StageRigFocus::FocusHungFixture(Strobe, Front, Stage);
	TestTrue(TEXT("A strobe keeps the plain hang"), StrobeHang.Aim == StageRigFocus::EHungAim::Straight
		&& StrobeHang.Rotation.Quaternion().Equals(FRotator(0.0, 0.0, 180.0).Quaternion(), 1.e-6));
	TestTrue(TEXT("HungRotation is the same rotation"), StageRigFocus::HungRotation(Blinder, Front, Stage).Quaternion().Equals(Aimed.Rotation.Quaternion(), 1.e-9));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
