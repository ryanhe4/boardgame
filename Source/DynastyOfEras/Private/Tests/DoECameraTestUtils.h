#pragma once

#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Engine/EngineTypes.h"
#include "Presentation/DoEBoardView.h"
#include "SceneView.h"

namespace DoE::Test::Camera
{
	/**
	 * The vertical field of view, in degrees, the board view's camera shows on a Width x Height screen: worked out by the
	 * engine's own projection, as a game viewport would, from a local player whose default is to keep the width (so only
	 * the camera's own aspect-ratio axis constraint can keep the height).
	 */
	inline double VerticalFOVDegrees(const ADoEBoardView& View, int32 Width, int32 Height)
	{
		UCameraComponent* Camera = const_cast<UCameraComponent*>(View.FindComponentByClass<UCameraComponent>());
		FMinimalViewInfo ViewInfo;
		Camera->GetCameraView(0.f, ViewInfo);
		FSceneViewProjectionData Projection;
		Projection.SetViewRectangle(FIntRect(0, 0, Width, Height));
		FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(ViewInfo, AspectRatio_MaintainXFOV, FIntRect(0, 0, Width, Height), Projection);
		// The perspective matrix's M[1][1] is 1 / tan(half the vertical field of view).
		return FMath::RadiansToDegrees(2.0 * FMath::Atan(1.0 / Projection.ProjectionMatrix.M[1][1]));
	}

	/**
	 * Whether Point shows through the board view's camera on a Width x Height screen, inside Margin (1 for the screen's
	 * edges, less to keep clear of them) of its half width and half height.
	 */
	inline bool ScreenShows(const ADoEBoardView& View, const FVector& Point, int32 Width, int32 Height, double Margin = 1.0)
	{
		const FVector Local = View.GetCameraRotation().UnrotateVector(Point - View.GetCameraLocation());
		const double HalfHeight = FMath::Tan(FMath::DegreesToRadians(VerticalFOVDegrees(View, Width, Height) * 0.5)) * Margin;
		const double HalfWidth = HalfHeight * Width / Height;
		return Local.X > 0.0 && FMath::Abs(Local.Y / Local.X) < HalfWidth && FMath::Abs(Local.Z / Local.X) < HalfHeight;
	}

	/** About how many pixels tall something Size units tall at Point shows through the board view's camera, on a screen Height lines tall. */
	inline double PixelsTall(const ADoEBoardView& View, const FVector& Point, double Size, int32 Width, int32 Height)
	{
		const double Depth = View.GetCameraRotation().UnrotateVector(Point - View.GetCameraLocation()).X;
		const double HalfHeight = FMath::Tan(FMath::DegreesToRadians(VerticalFOVDegrees(View, Width, Height) * 0.5));
		return Depth > 0.0 ? Size / Depth / (2.0 * HalfHeight) * Height : 0.0;
	}

	/** Where the camera's screen-center ray meets the horizontal plane at Height; the camera's location if it never does. */
	inline FVector ScreenCenterOnPlane(const ADoEBoardView& View, double Height)
	{
		const FVector From = View.GetCameraLocation();
		const FVector Direction = View.GetCameraRotation().Vector();
		if (FMath::IsNearlyZero(Direction.Z))
		{
			return From;
		}
		return From + Direction * ((Height - From.Z) / Direction.Z);
	}
}
