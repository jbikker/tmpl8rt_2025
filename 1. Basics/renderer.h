#pragma once

// The application. TheApp (precomp.h) also offers Init, Shutdown, MouseUp,
// MouseDown, MouseWheel, KeyUp and KeyDown: override them here when needed.
class Renderer : public TheApp
{
public:
	float3 Trace( Ray& ray );
	void Tick( float deltaTime );
	void UI();
	void MouseMove( int x, int y ) { mousePos = int2( x, y ); }
	// data members
	int2 mousePos = 0;
	Scene scene;
	Camera camera;
	bool animating = true;
	float animTime = 0;
	float frameTime = 10; // running average of the render time, in ms
	float frameTimeAlpha = 1; // weight of the newest frame in that average
};
