#include "precomp.h"
#include "scene.h"
#include "camera.h"
#include "renderer.h"

// -----------------------------------------------------------
// Evaluate light transport
// -----------------------------------------------------------
float3 Renderer::Trace( Ray& ray )
{
	scene.FindNearest( ray );
	if (ray.objIdx == -1) return 0; // or a fancy sky color
	float3 I = ray.O + ray.t * ray.D;
	float3 N = scene.GetNormal( ray.objIdx, I );
	float3 albedo = scene.GetAlbedo( ray.objIdx, I );
	/* visualize normal */ // return (N + 1) * 0.5f;
	/* visualize distance */ // return 0.1f * float3( ray.t, ray.t, ray.t );
	/* visualize albedo */ return albedo;
}

// -----------------------------------------------------------
// Main application tick function - Executed once per frame
// -----------------------------------------------------------
void Renderer::Tick( float deltaTime )
{
	// handle user input and animation before rendering the frame
	camera.HandleInput( deltaTime );
	if (animating) scene.SetTime( animTime += deltaTime * 0.002f );
	// pixel loop
	Timer t;
	// lines are executed as OpenMP parallel tasks (disabled in DEBUG)
#pragma omp parallel for schedule(dynamic)
	for (int y = 0; y < SCRHEIGHT; y++)
	{
		// trace a primary ray for each pixel on the line
		for (int x = 0; x < SCRWIDTH; x++)
		{
			Ray r = camera.GetPrimaryRay( (float)x, (float)y );
			float4 pixel = float4( Trace( r ), 0 );
			// translate the fp32 color to an rgb32 pixel
			screen->pixels[x + y * SCRWIDTH] = RGBF32_to_RGB8( &pixel );
		}
	}
	// performance report - running average, shown in UI()
	frameTime = (1 - frameTimeAlpha) * frameTime + frameTimeAlpha * t.elapsed() * 1000;
	if (frameTimeAlpha > 0.05f) frameTimeAlpha *= 0.5f;
}

// -----------------------------------------------------------
// Update user interface (imgui)
// -----------------------------------------------------------
void Renderer::UI()
{
	// performance
	const float fps = 1000.0f / frameTime, rps = (SCRWIDTH * SCRHEIGHT) / frameTime;
	ImGui::Text( "%5.2fms (%.1ffps) - %.1fMrays/s", frameTime, fps, rps / 1000 );
	// animation toggle
	ImGui::Checkbox( "Animate scene", &animating );
	// ray query on mouse
	Ray r = camera.GetPrimaryRay( (float)mousePos.x, (float)mousePos.y );
	scene.FindNearest( r );
	ImGui::Text( "Object id: %i", r.objIdx );
}