// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * The motor limits of one axis (pan or tilt) of a moving head, in degrees (Docs/ADR/0038 §2.1).
 *
 * MinDegrees..MaxDegrees is the axis's attribute range: the commanded value and the head never leave it. A value is absolute, so
 * the only path between two angles is the straight one inside the range. A 540° pan from -270 to +270 really turns 540°, and the
 * head never wraps across the ends.
 *
 * MaxSpeedDegPerSec <= 0 means no motor model: the axis snaps to every command, which is the behaviour of fixtures without speed
 * data. MaxAccelDegPerSec2 <= 0 with a positive speed means unlimited acceleration: the head starts and stops at full speed.
 */
struct FStageAxisLimits
{
	double MinDegrees = 0.0;
	double MaxDegrees = 0.0;
	double MaxSpeedDegPerSec = 0.0;
	double MaxAccelDegPerSec2 = 0.0;
};

/** Both axes' limits. A fixture without pan and tilt has no head and no limits. */
struct FStageHeadLimits
{
	FStageAxisLimits Pan;
	FStageAxisLimits Tilt;
};

/** Whether a head is moving (Docs/ADR/0038 §2.2): the motion subsystem ticks only while at least one head is Travelling. */
enum class EStageHeadMotionPhase : uint8
{
	/** At its commanded angles with zero velocity on both axes. Reached exactly, never "nearly": arrival snaps. */
	Settled,
	/** Moving towards its commanded angles (or braking after a new command it could not stop for in time). */
	Travelling
};

/**
 * The physical head of one fixture: where it points and how fast it turns, and the commanded angles it is chasing.
 *
 * The commanded angles are the fixture's pan and tilt attributes, the output of the mix that DMX sends, cues record and undo
 * restores. Pan and Tilt are where the motor has got to, which only the visuals read (Docs/ADR/0038 §2). Transient: never saved.
 */
struct FStageHeadState
{
	double Pan = 0.0;
	double Tilt = 0.0;
	double CommandedPan = 0.0;
	double CommandedTilt = 0.0;
	/** Degrees per second, signed. Exactly 0 once settled. */
	double PanVelocity = 0.0;
	double TiltVelocity = 0.0;
};

/**
 * The motor model of a moving head (Docs/ADR/0038 §2.1). It is pure: no UObject, safe on any thread, and deterministic for a
 * given sequence of time steps (Rules §54).
 *
 * Each axis follows the continuous time-optimal profile under its limits: it accelerates at MaxAccel, cruises at MaxSpeed, and
 * brakes at MaxAccel so as to stop on the commanded angle. Step integrates that profile exactly over the frame, segment by
 * segment (accelerate, cruise, brake, each in closed form), rather than taking one Euler step per frame. So the motion does not
 * depend on the frame rate or on frame times varying: a move from rest never passes its target, it arrives in the frame that
 * contains its continuous arrival time (GetMoveSeconds), and arrival puts the axis exactly on the target with zero velocity. A
 * per-frame braking speed computed from that frame's dt was tried first and passed targets whenever dt changed between frames
 * (STATE.md #142).
 *
 * A new command mid-move plans from the current position and velocity: a reversal brakes first instead of snapping. A command
 * inside the braking distance of a fast head cannot be met without exceeding MaxAccel, so the head passes it and comes back. That
 * is what a real motor does, and the only case where the head passes a target. The range is a hard end stop: an axis that would
 * leave it stops at the end, the way a head stops on its mechanical limit.
 *
 * Pan and tilt move independently, each at its own limits, as on most moving heads.
 */
namespace StageHeadMotion
{
	/**
	 * The longest time step integrated at once, in seconds. A longer frame (a hitch, a level load, a breakpoint) counts as this
	 * long, so a stall never makes a head jump across the stage: it simply moves later.
	 */
	inline constexpr double MaxStepSeconds = 0.1;

	/**
	 * Limits safe to use. A non-finite value becomes 0 (snap or unlimited acceleration), negative speeds and accelerations become
	 * 0, and a reversed range is put in order.
	 */
	MODULARSCENEBUILDER_API FStageAxisLimits SanitizeAxisLimits(const FStageAxisLimits& Limits);
	MODULARSCENEBUILDER_API FStageHeadLimits SanitizeLimits(const FStageHeadLimits& Limits);

	/** The time step actually integrated for a frame of DeltaSeconds: 0 for a non-finite or non-positive frame, at most MaxStepSeconds. */
	MODULARSCENEBUILDER_API double ClampDeltaSeconds(double DeltaSeconds);

	/**
	 * A head at rest on Pan and Tilt (clamped to the ranges), commanded to stay there. A non-finite angle takes the range's
	 * nearest value to 0. Used when a fixture appears and whenever the head must not travel: load, undo, duplicate, placement.
	 */
	MODULARSCENEBUILDER_API FStageHeadState MakeAtRest(const FStageHeadLimits& Limits, double Pan, double Tilt);

	/**
	 * Commands new angles, clamped to the ranges. A non-finite angle leaves that axis's command as it was. An axis without a motor
	 * model (MaxSpeedDegPerSec <= 0) snaps at once, so a fixture without speed data never has to travel. The position does not
	 * otherwise change here: Step moves it. Returns true if a commanded angle or the position changed.
	 */
	MODULARSCENEBUILDER_API bool SetCommanded(FStageHeadState& State, const FStageHeadLimits& Limits, double Pan, double Tilt);

	/** Puts the head at rest on new angles at once (MakeAtRest keeping nothing of the motion). Returns true if anything changed. */
	MODULARSCENEBUILDER_API bool Snap(FStageHeadState& State, const FStageHeadLimits& Limits, double Pan, double Tilt);

	/**
	 * New limits for a head that exists (the fixture's data changed). The position and the command are clamped into the new
	 * ranges, and an axis whose position had to be clamped stops. An axis that lost its motor model snaps to its command.
	 * Returns true if the state changed.
	 */
	MODULARSCENEBUILDER_API bool ApplyLimits(FStageHeadState& State, const FStageHeadLimits& Limits);

	/**
	 * Advances the head by one frame of DeltaSeconds (clamped by ClampDeltaSeconds). Returns true if the position changed. A
	 * settled head does not change.
	 */
	MODULARSCENEBUILDER_API bool Step(FStageHeadState& State, const FStageHeadLimits& Limits, double DeltaSeconds);

	MODULARSCENEBUILDER_API EStageHeadMotionPhase GetPhase(const FStageHeadState& State);

	/** GetPhase(State) == Settled. */
	MODULARSCENEBUILDER_API bool IsSettled(const FStageHeadState& State);

	/**
	 * The continuous-time duration of a move of DistanceDegrees from rest to rest under Limits (triangular profile when the
	 * distance is too short to reach full speed, trapezoidal otherwise). 0 for an axis without a motor model or no distance.
	 * Step arrives in the frame containing this time, at any frame rate. L2 uses it to pick bench speeds whose moves end within
	 * a fade.
	 */
	MODULARSCENEBUILDER_API double GetMoveSeconds(double DistanceDegrees, const FStageAxisLimits& Limits);

	/** The speed factor of the slowest movement speed (MovementSpeed 1): moves take 1 / SlowestSpeedScale = 50 times as long. */
	inline constexpr double SlowestSpeedScale = 0.02;

	/**
	 * Limits slowed by a movement-speed attribute value (Docs/ADR/0038 §2.3): 0 keeps them, 1 is the slowest. The factor is
	 * s = SlowestSpeedScale ^ MovementSpeed, so equal steps of the attribute slow moves by equal ratios. Speeds scale by s and
	 * accelerations by s², which stretches every move's time by exactly 1 / s (GetMoveSeconds) without changing its shape.
	 * MovementSpeed is clamped to 0..1, and a non-finite value counts as 0. Ranges are unchanged; an axis that snaps (speed 0) or
	 * has unlimited acceleration (0) keeps doing so.
	 */
	MODULARSCENEBUILDER_API FStageHeadLimits ScaleForMovementSpeed(const FStageHeadLimits& Limits, double MovementSpeed);
}
