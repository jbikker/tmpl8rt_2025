// Template, 2026 IGAD Edition
// Get the latest version from: https://github.com/jbikker/tmpl8
// IGAD/NHTV/BUAS/UU - Jacco Bikker - 2006-2026

#pragma once

// OpenGL texture that receives the rendered image every frame
class GLTexture
{
public:
	GLTexture( uint width, uint height );
	~GLTexture();
	void CopyFrom( Surface* src );
	GLuint ID = 0;
	uint width = 0, height = 0;
};

// shader that draws a texture to the window
class Shader
{
public:
	Shader( const char* vtext, const char* ftext );
	~Shader();
	void Bind();
	void SetInputTexture( uint slot, const char* name, GLTexture* texture );
	void Unbind();
private:
	uint vertex = 0;	// vertex shader identifier
	uint pixel = 0;		// fragment shader identifier
	uint ID = 0;		// shader program identifier
};

// generic error checking for OpenGL code
#define CheckGL() { _CheckGL( __FILE__, __LINE__ ); }
void _CheckGL( const char* f, int l );

// draw a full-screen quad
void DrawQuad();

// template function access
bool WindowHasFocus();
