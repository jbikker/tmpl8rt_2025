#pragma once

class Camera
{
public:
	Camera()
	{
		// setup a basic view frustum
		pos = float3( 0, 0, -2 );
		target = float3( 0, 0, -1 );
		topLeft = float3( -aspect, 1, 0 );
		topRight = float3( aspect, 1, 0 );
		bottomLeft = float3( -aspect, -1, 0 );
	}
	Ray GetPrimaryRay( const float x, const float y ) const
	{
		// calculate pixel position on virtual screen plane
		const float u = x * (1.0f / SCRWIDTH);
		const float v = y * (1.0f / SCRHEIGHT);
		const float3 P = topLeft + u * (topRight - topLeft) + v * (bottomLeft - topLeft);
		return Ray( pos, normalize( P - pos ) );
	}
	// Moves and turns the camera with the keyboard. Returns true if the camera
	// changed, e.g. to know when accumulated samples must be discarded.
	bool HandleInput( const float t )
	{
		if (!WindowHasFocus()) return false;
		float speed = 0.0025f * t;
		float3 ahead = normalize( target - pos );
		float3 tmpUp( 0, 1, 0 );
		float3 right = normalize( cross( tmpUp, ahead ) );
		float3 up = normalize( cross( ahead, right ) );
		bool changed = false;
		if (IsKeyDown( GLFW_KEY_A )) pos -= speed * 2 * right, changed = true;
		if (IsKeyDown( GLFW_KEY_D )) pos += speed * 2 * right, changed = true;
		if (IsKeyDown( GLFW_KEY_W )) pos += speed * 2 * ahead, changed = true;
		if (IsKeyDown( GLFW_KEY_S )) pos -= speed * 2 * ahead, changed = true;
		if (IsKeyDown( GLFW_KEY_R )) pos += speed * 2 * up, changed = true;
		if (IsKeyDown( GLFW_KEY_F )) pos -= speed * 2 * up, changed = true;
		target = pos + ahead;
		if (IsKeyDown( GLFW_KEY_UP )) target += speed * up, changed = true;
		if (IsKeyDown( GLFW_KEY_DOWN )) target -= speed * up, changed = true;
		if (IsKeyDown( GLFW_KEY_LEFT )) target -= speed * right, changed = true;
		if (IsKeyDown( GLFW_KEY_RIGHT )) target += speed * right, changed = true;
		if (!changed) return false;
		ahead = normalize( target - pos );
		up = normalize( cross( ahead, right ) );
		right = normalize( cross( up, ahead ) );
		topLeft = pos + ahead * 2.0f - aspect * right + up;
		topRight = pos + ahead * 2.0f + aspect * right + up;
		bottomLeft = pos + ahead * 2.0f - aspect * right - up;
		return true;
	}
	float aspect = (float)SCRWIDTH / (float)SCRHEIGHT;
	float3 pos, target;
	float3 topLeft, topRight, bottomLeft;
};
