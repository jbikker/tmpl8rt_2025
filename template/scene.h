#pragma once

// -----------------------------------------------------------
// scene.h
// Simple test scene for ray tracing experiments. Goals:
// - Super-fast scene intersection
// - Easy interface: scene.FindNearest / IsOccluded
// - With normals and albedo: GetNormal / GetAlbedo
// - Area light source (animated), for light transport
// - Primitives can be hit from inside - for dielectrics
// - Can be extended with other primitives and/or a BVH
// - Optionally animated - for temporal experiments
// - Not everything is axis aligned - for cache experiments
// - Can be evaluated at arbitrary time - for motion blur
// - Has some high-frequency details - for filtering
// -----------------------------------------------------------

class alignas(64) Ray
{
public:
	Ray() = default;
	Ray( const float3 origin, const float3 direction, const float distance = LARGE_FLOAT, const int idx = -1 )
	{
		O = origin, D = direction, t = distance;
		// calculate reciprocal ray direction for triangles and AABBs
		rD = float3( 1 / D.x, 1 / D.y, 1 / D.z );
		objIdx = idx;
	}
	float3 IntersectionPoint() const { return O + t * D; }
	// ray data
	float3 O, D, rD;
	float t = LARGE_FLOAT;
	int objIdx = -1;
};

// -----------------------------------------------------------
// Sphere primitive
// Basic sphere, with explicit support for rays that start
// inside it. Good candidate for a dielectric material.
// -----------------------------------------------------------
class Sphere
{
public:
	Sphere() = default;
	Sphere( int idx, float3 p, float r ) :
		pos( p ), r2( r* r ), invr( 1 / r ), objIdx( idx ) {
	}
	void Intersect( Ray& ray ) const
	{
		float3 oc = ray.O - pos;
		float b = dot( oc, ray.D );
		float c = dot( oc, oc ) - r2;
		float t, d = b * b - c;
		if (d <= 0) return;
		d = sqrtf( d ), t = -b - d;
		bool hit = t < ray.t && t > 0;
		if (hit)
		{
			ray.t = t, ray.objIdx = objIdx;
			return;
		}
		if (c > 0) return; // we're outside; safe to skip option 2
		t = d - b, hit = t < ray.t && t > 0;
		if (hit) ray.t = t, ray.objIdx = objIdx;
	}
	bool IsOccluded( const Ray& ray ) const
	{
		float3 oc = ray.O - pos;
		float b = dot( oc, ray.D );
		float c = dot( oc, oc ) - r2;
		float t, d = b * b - c;
		if (d <= 0) return false;
		d = sqrtf( d ), t = -b - d;
		bool hit = t < ray.t && t > 0;
		return hit;
	}
	float3 GetNormal( const float3 I ) const
	{
		return (I - pos) * invr;
	}
	float3 GetAlbedo( const float3 I ) const
	{
		return float3( 0.93f );
	}
	float3 pos;
	float r2 = 0, invr = 0;
	int objIdx = -1;
};

// -----------------------------------------------------------
// Plane primitive
// Basic infinite plane, defined by a normal and a distance
// from the origin (in the direction of the normal). Optionally
// textured; the texture mapping is specific to the room walls.
// -----------------------------------------------------------
class Plane
{
public:
	Plane() = default;
	Plane( int idx, float3 normal, float dist ) : N( normal ), d( dist ), objIdx( idx ) {}
	void Intersect( Ray& ray ) const
	{
		float t = -(dot( ray.O, N ) + d) / (dot( ray.D, N ));
		if (t < ray.t && t > 0) ray.t = t, ray.objIdx = objIdx;
	}
	float3 GetNormal( const float3 I ) const
	{
		return N;
	}
	float3 GetAlbedo( const float3 I ) const
	{
		if (N.y == 1)
		{
			// floor: checkerboard with tiles of 0.5 x 0.5. Adding 96 keeps the
			// coordinates positive, so that (int) does not produce a double tile
			// around 0; the extra 0.01 keeps tile edges off whole numbers.
			int ix = (int)(I.x * 2 + 96.01f), iz = (int)(I.z * 2 + 96.01f);
			// two tiles get a much finer checkerboard: deliberate aliasing, for filtering
			if (ix == 98 && iz == 98) ix = (int)(I.x * 32.01f), iz = (int)(I.z * 32.01f);
			if (ix == 94 && iz == 98) ix = (int)(I.x * 64.01f), iz = (int)(I.z * 64.01f);
			return float3( ((ix + iz) & 1) ? 1 : 0.3f );
		}
		if (!texture) return float3( 0.93f );
		// textured walls; v runs from the ceiling (y = 2) down to the floor (y = -1)
		const float v = (2 - I.y) * (1.0f / 3);
		if (N.z == -1) return Texel( (I.x + 4) * (1.0f / 8), v ); // back wall: u from x = -4..4
		return Texel( (I.z - 4) * (1.0f / 7), v ); // side walls: u from z = -3..4
		}
	// nearest texel at (u, v), repeating; texture sizes must be powers of 2
	float3 Texel( const float u, const float v ) const
		{
		const int x = (int)(u * texture->width) & (texture->width - 1);
		const int y = (int)(v * texture->height) & (texture->height - 1);
		const uint p = texture->pixels[x + y * texture->width];
		return float3( (float)((p >> 16) & 255), (float)((p >> 8) & 255), (float)(p & 255) ) * (1.0f / 255);
	}
	float3 N;
	float d;
	int objIdx = -1;
	const Surface* texture = 0;
};

// -----------------------------------------------------------
// Cube primitive
// Oriented cube. Rays may start inside it, so this is a good
// candidate for glass.
// -----------------------------------------------------------
class Cube
{
public:
	Cube() = default;
	Cube( int idx, float3 pos, float3 size, mat4 transform = mat4::Identity() )
	{
		objIdx = idx;
		b[0] = float4( pos - 0.5f * size, 1 );
		b[1] = float4( pos + 0.5f * size, 1 );
		T = transform, invT = transform.FastInvertedTransformNoScale();
	}
	void Intersect( Ray& ray ) const
	{
		// 'rotate' the cube by transforming the ray into object space
		// using the inverse of the cube transform.
		float3 O = TransformPosition( ray.O, invT );
		float3 D = TransformVector( ray.D, invT );
		float rDx = 1 / D.x, rDy = 1 / D.y, rDz = 1 / D.z;
		int signx = D.x < 0, signy = D.y < 0, signz = D.z < 0;
		float tmin = (b[signx].x - O.x) * rDx;
		float tmax = (b[1 - signx].x - O.x) * rDx;
		float tymin = (b[signy].y - O.y) * rDy;
		float tymax = (b[1 - signy].y - O.y) * rDy;
		if (tmin > tymax || tymin > tmax) return;
		tmin = max( tmin, tymin ), tmax = min( tmax, tymax );
		float tzmin = (b[signz].z - O.z) * rDz;
		float tzmax = (b[1 - signz].z - O.z) * rDz;
		if (tmin > tzmax || tzmin > tmax) return;
		tmin = max( tmin, tzmin ), tmax = min( tmax, tzmax );
		if (tmin > 0)
		{
			if (tmin < ray.t) ray.t = tmin, ray.objIdx = objIdx;
		}
		else if (tmax > 0)
		{
			if (tmax < ray.t) ray.t = tmax, ray.objIdx = objIdx;
		}
	}
	bool IsOccluded( const Ray& ray ) const
	{
		float3 O = TransformPosition( ray.O, invT );
		float3 D = TransformVector( ray.D, invT );
		float rDx = 1 / D.x, rDy = 1 / D.y, rDz = 1 / D.z;
		float t1 = (b[0].x - O.x) * rDx, t2 = (b[1].x - O.x) * rDx;
		float t3 = (b[0].y - O.y) * rDy, t4 = (b[1].y - O.y) * rDy;
		float t5 = (b[0].z - O.z) * rDz, t6 = (b[1].z - O.z) * rDz;
		float tmin = max( max( min( t1, t2 ), min( t3, t4 ) ), min( t5, t6 ) );
		float tmax = min( min( max( t1, t2 ), max( t3, t4 ) ), max( t5, t6 ) );
		if (tmin > tmax || tmax <= 0) return false;
		const float t = tmin > 0 ? tmin : tmax; // for a ray that starts inside: the exit
		return t < ray.t;
	}
	float3 GetNormal( const float3 I ) const
	{
		// transform intersection point to object space
		float3 objI = TransformPosition( I, invT );
		// determine normal in object space
		float3 N = float3( -1, 0, 0 );
		float d0 = fabs( objI.x - b[0].x ), d1 = fabs( objI.x - b[1].x );
		float d2 = fabs( objI.y - b[0].y ), d3 = fabs( objI.y - b[1].y );
		float d4 = fabs( objI.z - b[0].z ), d5 = fabs( objI.z - b[1].z );
		float minDist = d0;
		if (d1 < minDist) minDist = d1, N.x = 1;
		if (d2 < minDist) minDist = d2, N = float3( 0, -1, 0 );
		if (d3 < minDist) minDist = d3, N = float3( 0, 1, 0 );
		if (d4 < minDist) minDist = d4, N = float3( 0, 0, -1 );
		if (d5 < minDist) minDist = d5, N = float3( 0, 0, 1 );
		// return normal in world space
		return TransformVector( N, T );
	}
	float3 GetAlbedo( const float3 I ) const
	{
		return float3( 1, 1, 1 );
	}
	float3 b[2];
	mat4 T, invT;
	int objIdx = -1;
};

// -----------------------------------------------------------
// Quad primitive
// Oriented quad, intended to be used as a light source.
// -----------------------------------------------------------
class Quad
{
public:
	Quad() = default;
	Quad( int idx, float s, mat4 transform = mat4::Identity() )
	{
		objIdx = idx;
		size = s * 0.5f;
		T = transform, invT = transform.FastInvertedTransformNoScale();
	}
	void Intersect( Ray& ray ) const
	{
		const float Oy = invT.cell[4] * ray.O.x + invT.cell[5] * ray.O.y + invT.cell[6] * ray.O.z + invT.cell[7];
		const float Dy = invT.cell[4] * ray.D.x + invT.cell[5] * ray.D.y + invT.cell[6] * ray.D.z;
		const float t = Oy / -Dy;
		if (t < ray.t && t > 0)
		{
			const float Ox = invT.cell[0] * ray.O.x + invT.cell[1] * ray.O.y + invT.cell[2] * ray.O.z + invT.cell[3];
			const float Oz = invT.cell[8] * ray.O.x + invT.cell[9] * ray.O.y + invT.cell[10] * ray.O.z + invT.cell[11];
			const float Dx = invT.cell[0] * ray.D.x + invT.cell[1] * ray.D.y + invT.cell[2] * ray.D.z;
			const float Dz = invT.cell[8] * ray.D.x + invT.cell[9] * ray.D.y + invT.cell[10] * ray.D.z;
			const float Ix = Ox + t * Dx, Iz = Oz + t * Dz;
			if (Ix > -size && Ix < size && Iz > -size && Iz < size)
				ray.t = t, ray.objIdx = objIdx;
		}
	}
	bool IsOccluded( const Ray& ray ) const
	{
		const float Oy = invT.cell[4] * ray.O.x + invT.cell[5] * ray.O.y + invT.cell[6] * ray.O.z + invT.cell[7];
		const float Dy = invT.cell[4] * ray.D.x + invT.cell[5] * ray.D.y + invT.cell[6] * ray.D.z;
		const float t = Oy / -Dy;
		if (t < ray.t && t > 0)
		{
			const float Ox = invT.cell[0] * ray.O.x + invT.cell[1] * ray.O.y + invT.cell[2] * ray.O.z + invT.cell[3];
			const float Oz = invT.cell[8] * ray.O.x + invT.cell[9] * ray.O.y + invT.cell[10] * ray.O.z + invT.cell[11];
			const float Dx = invT.cell[0] * ray.D.x + invT.cell[1] * ray.D.y + invT.cell[2] * ray.D.z;
			const float Dz = invT.cell[8] * ray.D.x + invT.cell[9] * ray.D.y + invT.cell[10] * ray.D.z;
			const float Ix = Ox + t * Dx, Iz = Oz + t * Dz;
			return Ix > -size && Ix < size && Iz > -size && Iz < size;
		}
		return false;
	}
	float3 GetNormal( const float3 I ) const
	{
		// TransformVector( float3( 0, -1, 0 ), T )
		return float3( -T.cell[1], -T.cell[5], -T.cell[9] );
	}
	float3 GetAlbedo( const float3 I ) const
	{
		return float3( 10 );
	}
	float size;
	mat4 T, invT;
	int objIdx = -1;
};

// -----------------------------------------------------------
// Torus primitive
// Torus around the local z-axis, with ring radius a and tube
// radius b, placed in the scene with matrix T. Rays may start
// inside the tube, so this is a good candidate for glass.
// The intersection is found by finding the roots of a quartic
// polynomial in t. The derivative of that quartic (a cubic) is
// solved analytically; between its roots the quartic is
// monotonic, so a sign change there brackets exactly one root.
// -----------------------------------------------------------
class Torus
{
public:
	Torus() = default;
	Torus( int idx, float a, float b ) : objIdx( idx )
	{
		rc2 = a * a, rt2 = b * b;
		T = invT = mat4::Identity();
		r2 = sqrf( a + b );
	}
	void Intersect( Ray& ray ) const
	{
		const double t = FindRoot( ray, false );
		if (t > 0 && (float)t < ray.t) ray.t = (float)t, ray.objIdx = objIdx;
	}
	bool IsOccluded( const Ray& ray ) const
	{
		return FindRoot( ray, true ) > 0;
	}
	float3 GetNormal( const float3 I ) const
	{
		float3 L = TransformPosition( I, invT );
		float3 N = normalize( L * (dot( L, L ) - rt2 - rc2 * float3( 1, 1, -1 )) );
		return TransformVector( N, T );
	}
	float3 GetAlbedo( const float3 I ) const
	{
		return float3( 1 ); // material.albedo;
	}
	float rt2, rc2, r2;
	int objIdx;
	mat4 T, invT;
private:
	// nearest intersection distance in (0, ray.t), or -1 if there is none.
	// With anyHit set, returns 1 as soon as an intersection is known to exist.
	double FindRoot( const Ray& ray, const bool anyHit ) const
	{
		// ray in object space, in double precision, with a normalized direction
		const float3 Of = TransformPosition( ray.O, invT ), Df = TransformVector( ray.D, invT );
		double ox = Of.x, oy = Of.y, oz = Of.z, dx = Df.x, dy = Df.y, dz = Df.z;
		const double len = sqrt( dx * dx + dy * dy + dz * dz ), rlen = 1 / len;
		dx *= rlen, dy *= rlen, dz *= rlen;
		const double tmax = ray.t * len;
		// clip against the bounding sphere, slightly enlarged: the torus touches
		// the exact sphere at its outer equator
		const double b = ox * dx + oy * dy + oz * dz, c = ox * ox + oy * oy + oz * oz - r2 * 1.002;
		double h = b * b - c;
		if (h < 0) return -1;
		h = sqrt( h );
		const double t0 = -b - h, t1 = -b + h;
		if (t1 <= 0 || t0 >= tmax) return -1;
		// move the origin to the sphere entry point, for numerical stability
		const double toff = t0 > 0 ? t0 : 0, tend = (t1 < tmax ? t1 : tmax) - toff;
		ox += toff * dx, oy += toff * dy, oz += toff * dz;
		// quartic t^4 + a3 t^3 + a2 t^2 + a1 t + a0; negative inside the tube
		const double k = ox * dx + oy * dy + oz * dz, s = ox * ox + oy * oy + oz * oz + rc2 - rt2;
		const double a3 = 4 * k, a2 = 4 * k * k + 2 * s - 4 * rc2 * (dx * dx + dy * dy);
		const double a1 = 4 * k * s - 8 * rc2 * (ox * dx + oy * dy), a0 = s * s - 4 * rc2 * (ox * ox + oy * oy);
		// roots of the derivative split [0, tend] into monotonic intervals
		double cp[4];
		const int n = SolveCubic( 0.75 * a3, 0.5 * a2, 0.25 * a1, cp );
		cp[n] = tend;
		double ta = 0, fa = a0;
		for (int i = 0; i <= n; i++)
		{
			double tb = cp[i] < tend ? cp[i] : tend;
			if (tb <= ta) continue;
			const double fb = (((tb + a3) * tb + a2) * tb + a1) * tb + a0;
			if ((fa < 0) != (fb < 0))
			{
				if (anyHit) return 1;
				// safeguarded Newton iteration on the bracketed root
				double lo = ta, hi = tb, flo = fa, t = ta - fa * (tb - ta) / (fb - fa);
				for (int j = 0; j < 64; j++)
				{
					const double ft = (((t + a3) * t + a2) * t + a1) * t + a0;
					if (ft == 0) break;
					if ((ft < 0) == (flo < 0)) lo = t, flo = ft; else hi = t;
					const double df = ((4 * t + 3 * a3) * t + 2 * a2) * t + a1;
					double tn = t - ft / df;
					if (!(tn > lo && tn < hi)) tn = 0.5 * (lo + hi);
					const bool done = fabs( tn - t ) < 1e-9;
					t = tn;
					if (done) break;
				}
				return (toff + t) * rlen;
			}
			ta = tb, fa = fb;
		}
		return -1;
	}
	// real roots of x^3 + b x^2 + c x + d, in ascending order
	static int SolveCubic( const double b, const double c, const double d, double* x )
	{
		const double b3 = b * (1.0 / 3), p = c - b * b3, q = 2 * b3 * b3 * b3 - b3 * c + d;
		const double disc = q * q * 0.25 + p * p * p * (1.0 / 27);
		if (disc > 0)
		{
			const double sd = sqrt( disc );
			x[0] = std::cbrt( -0.5 * q + sd ) + std::cbrt( -0.5 * q - sd ) - b3;
			return 1;
	}
		if (p == 0) { x[0] = -b3; return 1; }
		// three real roots: trigonometric method
		const double m = 2 * sqrt( -p * (1.0 / 3) );
		double arg = 3 * q / (p * m);
		arg = arg < -1 ? -1 : (arg > 1 ? 1 : arg);
		const double phi = acos( arg ) * (1.0 / 3);
		x[0] = m * cos( phi + 2 * PI / 3 ) - b3; // smallest
		x[1] = m * cos( phi - 2 * PI / 3 ) - b3;
		x[2] = m * cos( phi ) - b3; // largest
		return 3;
	}
};

// -----------------------------------------------------------
// Scene class
// We intersect this. The query is internally forwarded to the
// list of primitives, so that the nearest hit can be returned.
// For this hit (distance, obj id), we can query the normal and
// albedo.
// To add a primitive, update all of these, which select by objIdx:
// - the ObjIdx enum, the constructor and the data members
// - FindNearest, and IsOccluded if it should cast shadows
// - GetNormal and GetAlbedo; note that the walls are found with
//   index arithmetic (LEFT_WALL..BACK_WALL), so keep them together
// - GetReflectivity, GetRefractivity and GetAbsorption
// -----------------------------------------------------------
class Scene
{
public:
	// object indices, as stored in Ray::objIdx
	enum ObjIdx
	{
		LIGHT = 0, BALL, CORNERS, CUBE,
		LEFT_WALL, RIGHT_WALL, FLOOR, CEILING, FRONT_WALL, BACK_WALL,
		TORUS
	};
	Scene()
	{
		light = Quad( LIGHT, 1 );
		ball = Sphere( BALL, float3( 0 ), 0.6f );
		corners = Sphere( CORNERS, float3( 0, 2.5f, -3.07f ), 8 ); // seen from the inside
		cube = Cube( CUBE, float3( 0 ), float3( 1.15f ) );
		plane[0] = Plane( LEFT_WALL, float3( 1, 0, 0 ), 3 );
		plane[1] = Plane( RIGHT_WALL, float3( -1, 0, 0 ), 2.99f );
		plane[2] = Plane( FLOOR, float3( 0, 1, 0 ), 1 );
		plane[3] = Plane( CEILING, float3( 0, -1, 0 ), 2 );
		plane[4] = Plane( FRONT_WALL, float3( 0, 0, 1 ), 3 );
		plane[5] = Plane( BACK_WALL, float3( 0, 0, -1 ), 3.99f );
		plane[0].texture = &red, plane[1].texture = &blue, plane[5].texture = &logo;
		torus = Torus( TORUS, 0.8f, 0.25f );
		torus.T = mat4::Translate( -0.25f, 0, 2 ) * mat4::RotateX( PI / 4 );
		torus.invT = torus.T.Inverted();
		SetTime( 0 );
	}
	Scene( const Scene& ) = delete; // owns its textures
	void SetTime( float t )
	{
		// default time for the scene is simply 0. Updating the time per frame
		// enables animation. Updating it per ray can be used for motion blur.
		animTime = t;
		// light source animation: swing
		mat4 M1base = mat4::Translate( float3( 0, 2.6f, 2 ) );
		mat4 M1 = M1base * mat4::RotateZ( sinf( animTime * 0.6f ) * 0.1f ) * mat4::Translate( float3( 0, -0.9f, 0 ) );
		light.T = M1, light.invT = M1.FastInvertedTransformNoScale();
		// cube animation: spin
		mat4 M2base = mat4::RotateX( PI / 4 ) * mat4::RotateZ( PI / 4 );
		mat4 M2 = mat4::Translate( float3( 1.8f, 0, 2.5f ) ) * mat4::RotateY( animTime * 0.5f ) * M2base;
		cube.T = M2, cube.invT = M2.FastInvertedTransformNoScale();
		// ball animation: bounce
		float tm = 1 - sqrf( fmodf( animTime, 2.0f ) - 1 );
		ball.pos = float3( -1.8f, -0.4f + tm, 1 );
	}
	float3 GetLightPos() const
	{
		// point light position: the centre of the swinging quad, just below it
		return TransformPosition( float3( 0 ), light.T ) - float3( 0, 0.01f, 0 );
	}
	float3 RandomPointOnLight( const float r0, const float r1 ) const
	{
		// get a random position on the swinging quad
		const float size = light.size;
		float3 corner1 = TransformPosition( float3( -size, 0, -size ), light.T );
		float3 corner2 = TransformPosition( float3( size, 0, -size ), light.T );
		float3 corner3 = TransformPosition( float3( -size, 0, size ), light.T );
		return corner1 + r0 * (corner2 - corner1) + r1 * (corner3 - corner1);
	}
	float3 RandomPointOnLight( uint& seed ) const
	{
		return RandomPointOnLight( RandomFloat( seed ), RandomFloat( seed ) );
	}
	void GetLightQuad( float3& v0, float3& v1, float3& v2, float3& v3 ) const
	{
		// return the four corners of the swinging quad, clockwise, for solid angle sampling
		const float size = light.size;
		v0 = TransformPosition( float3( -size, 0, size ), light.T );
		v1 = TransformPosition( float3( size, 0, size ), light.T );
		v2 = TransformPosition( float3( size, 0, -size ), light.T );
		v3 = TransformPosition( float3( -size, 0, -size ), light.T );
	}
	float3 GetLightColor() const
	{
		return float3( 24, 24, 22 );
	}
	float3 GetAreaLightColor() const
	{
		return light.GetAlbedo( float3( 0 ) );
	}
	float GetLightArea() const
	{
		return sqrf( light.size * 2 );
	}
	constexpr float GetLightCount() const
	{
		return 1;
	}
	void IntersectWalls( Ray& ray, const int axis ) const
	{
		// shortcut for the axis-aligned room walls: of the two walls on an axis,
		// only the one the ray moves towards can be hit. This assumes that the
		// ray starts inside the room. plane[2 * axis] faces +axis, plane[2 * axis + 1]
		// faces -axis; for these planes, dot( O, N ) + d = 0 simplifies to one axis.
		const Plane& p = plane[2 * axis + (ray.D[axis] < 0 ? 0 : 1)];
		const float t = -(ray.O[axis] + p.d * p.N[axis]) * ray.rD[axis];
		if (t < ray.t && t > 0) ray.t = t, ray.objIdx = p.objIdx;
	}
	void FindNearest( Ray& ray ) const
	{
		IntersectWalls( ray, 0 );
		IntersectWalls( ray, 1 );
		IntersectWalls( ray, 2 );
		light.Intersect( ray );
		ball.Intersect( ray );
		corners.Intersect( ray );
		cube.Intersect( ray );
		torus.Intersect( ray );
	}
	bool IsOccluded( const Ray& ray ) const
	{
		if (cube.IsOccluded( ray )) return true;
		if (ball.IsOccluded( ray )) return true;
		if (light.IsOccluded( ray )) return true;
		if (torus.IsOccluded( ray )) return true;
		return false; // skip the walls and the rounded corners
	}
	float3 GetNormal( const int objIdx, const float3 I ) const
	{
		// we get the normal after finding the nearest intersection:
		// this way we prevent calculating it multiple times.
		// The normal is the geometric outward normal; it is not flipped
		// towards the ray. Note that the room is seen from the inside of
		// the 'rounded corners' sphere.
		if (objIdx == -1) return float3( 0 ); // or perhaps we should just crash
		if (objIdx == LIGHT) return light.GetNormal( I );
		if (objIdx == BALL) return ball.GetNormal( I );
		if (objIdx == CORNERS) return corners.GetNormal( I );
		if (objIdx == CUBE) return cube.GetNormal( I );
		if (objIdx == TORUS) return torus.GetNormal( I );
		return plane[objIdx - LEFT_WALL].N; // walls
	}
	float3 GetAlbedo( int objIdx, float3 I ) const
	{
		if (objIdx == -1) return float3( 0 ); // or perhaps we should just crash
		if (objIdx == LIGHT) return light.GetAlbedo( I );
		if (objIdx == BALL) return ball.GetAlbedo( I );
		if (objIdx == CORNERS) return corners.GetAlbedo( I );
		if (objIdx == CUBE) return cube.GetAlbedo( I );
		if (objIdx == TORUS) return torus.GetAlbedo( I );
		return plane[objIdx - LEFT_WALL].GetAlbedo( I ); // walls
	}
	float GetReflectivity( int objIdx ) const
	{
		if (objIdx == BALL) return 1;
		if (objIdx == FLOOR) return 0.3f;
		return 0;
	}
	float GetRefractivity( int objIdx ) const
	{
		return (objIdx == CUBE || objIdx == TORUS) ? 1.0f : 0.0f;
	}
	float3 GetAbsorption( int objIdx ) const
	{
		return objIdx == CUBE ? float3( 0.5f, 0, 0.5f ) : float3( 0 );
	}
	// textures for the walls
	Surface logo{ "../assets/logo.png" }, red{ "../assets/red.png" }, blue{ "../assets/blue.png" };
	// scene data
	alignas(64) // start a new cacheline here
		float animTime = 0;
	Quad light;
	Sphere ball;
	Sphere corners;
	Cube cube;
	Plane plane[6];
	Torus torus;
};
