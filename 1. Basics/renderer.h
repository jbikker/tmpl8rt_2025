#pragma once

#include "scene.h"
#include "camera.h"

// The application. TheApp (precomp.h) also offers Init, Shutdown, MouseUp,
// MouseDown, MouseWheel, KeyUp and KeyDown: override them here when needed.
class Renderer : public TheApp
{
public:
	float3 Trace( Ray& ray );
	void Tick( float deltaTime );
	void UI();
	void MouseMove( int x, int y ) { mousePos.x = x, mousePos.y = y; }
	// data members
	int2 mousePos;
	Scene scene;
	Camera camera;
	bool animating = true;
	float anim_time = 0;
	float frameTime = 10; // running average of the render time, in ms
};
