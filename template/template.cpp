// Template, 2026 IGAD Edition
// Get the latest version from: https://github.com/jbikker/tmpl8
// IGAD/NHTV/BUAS/UU - Jacco Bikker - 2006-2026

#include "precomp.h"

#ifdef _MSC_VER
#pragma comment( linker, "/subsystem:windows /ENTRY:mainCRTStartup" )
#endif

using namespace Tmpl8;

// Enable usage of dedicated GPUs in notebooks
// Note: this does cause the linker to produce a .lib and .exp file;
// see http://developer.download.nvidia.com/devzone/devcenter/gamegraphics/files/OptimusRenderingPolicies.pdf
#ifdef WIN32
extern "C"
{
	__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
}

extern "C"
{
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

GLFWwindow* window = 0;
GLFWwindow* GetGLFWWindow() { return window; }
static bool hasFocus = true, running = true;
static GLTexture* renderTarget = 0;
static int scrwidth = 0, scrheight = 0;
static TheApp* app = 0;
uint keystate[512] = { 0 };

// static member data for instruction set support class
static const CPUCaps cpucaps;

// provide access to the render target, for OpenCL / OpenGL interop
GLTexture* GetRenderTarget() { return renderTarget; }

// provide access to window focus state
bool WindowHasFocus() { return hasFocus; }

// provide access to key state array
bool IsKeyDown( const uint key ) { return keystate[key & 511] == 1; }

// GLFW callbacks
void InitRenderTarget( int w, int h )
{
	// allocate render target and surface
	scrwidth = w, scrheight = h;
	renderTarget = new GLTexture( scrwidth, scrheight, GLTexture::INTTARGET );
}
void ReshapeWindowCallback( GLFWwindow*, int w, int h )
{
	glViewport( 0, 0, w, h );
}
void KeyEventCallback( GLFWwindow*, int key, int, int action, int )
{
	if (key == GLFW_KEY_ESCAPE) running = false;
	if (action == GLFW_PRESS) { if (app) if (key >= 0) app->KeyDown( key ); keystate[key & 511] = 1; }
	else if (action == GLFW_RELEASE) { if (app) if (key >= 0) app->KeyUp( key ); keystate[key & 511] = 0; }
}
void CharEventCallback( GLFWwindow*, uint ) { /* nothing here yet */ }
void WindowFocusCallback( GLFWwindow*, int focused ) { hasFocus = (focused == GL_TRUE); }
void MouseButtonCallback( GLFWwindow*, int button, int action, int )
{
	if (action == GLFW_PRESS) { if (app) app->MouseDown( button ); }
	else if (action == GLFW_RELEASE) { if (app) app->MouseUp( button ); }
}
void MouseScrollCallback( GLFWwindow*, double, double y )
{
	app->MouseWheel( (float)y );
}
void MousePosCallback( GLFWwindow*, double x, double y )
{
	if (app) app->MouseMove( (int)x, (int)y );
}
void ErrorCallback( int, const char* description )
{
	fprintf( stderr, "GLFW Error: %s\n", description );
}

// Application entry point
int main()
{
	// open a window
	if (!glfwInit()) FatalError( "glfwInit failed." );
	glfwSetErrorCallback( ErrorCallback );
	glfwWindowHint( GLFW_CONTEXT_VERSION_MAJOR, 3 ); // 3.3 is enough for our needs
	glfwWindowHint( GLFW_CONTEXT_VERSION_MINOR, 3 );
	glfwWindowHint( GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE );
	glfwWindowHint( GLFW_STENCIL_BITS, GL_FALSE );
	glfwWindowHint( GLFW_RESIZABLE, GL_FALSE /* easier :) */ );
#ifdef FULLSCREEN
	window = glfwCreateWindow( SCRWIDTH, SCRHEIGHT, "Tmpl8RT", glfwGetPrimaryMonitor(), 0 );
#else
#ifdef DOUBLESIZE
	window = glfwCreateWindow( SCRWIDTH * 2, SCRHEIGHT * 2, "Tmpl8RT", 0, 0 );
#else
	window = glfwCreateWindow( SCRWIDTH, SCRHEIGHT, "Tmpl8RT", 0, 0 );
#endif
#endif
	if (!window) FatalError( "glfwCreateWindow failed." );
	glfwMakeContextCurrent( window );
	// register callbacks
	glfwSetWindowSizeCallback( window, ReshapeWindowCallback );
	glfwSetKeyCallback( window, KeyEventCallback );
	glfwSetWindowFocusCallback( window, WindowFocusCallback );
	glfwSetMouseButtonCallback( window, MouseButtonCallback );
	glfwSetScrollCallback( window, MouseScrollCallback );
	glfwSetCursorPosCallback( window, MousePosCallback );
	glfwSetCharCallback( window, CharEventCallback );
	// initialize GLAD
	if (gladLoadGL() == 0) FatalError( "Loading OpenGL functions failed." );
	glfwSwapInterval( 0 );
	// prepare OpenGL state
	glDisable( GL_DEPTH_TEST );
	glDisable( GL_CULL_FACE );
	glDisable( GL_BLEND );
	CheckGL();
	// we want a console window for text output
#ifndef FULLSCREEN
#ifdef _WIN32
	CONSOLE_SCREEN_BUFFER_INFO coninfo;
	AllocConsole();
	GetConsoleScreenBufferInfo( GetStdHandle( STD_OUTPUT_HANDLE ), &coninfo );
	coninfo.dwSize.X = 1280;
	coninfo.dwSize.Y = 800;
	SetConsoleScreenBufferSize( GetStdHandle( STD_OUTPUT_HANDLE ), coninfo.dwSize );
	FILE* file = nullptr;
	freopen_s( &file, "CON", "w", stdout );
	freopen_s( &file, "CON", "w", stderr );
	SetWindowPos( GetConsoleWindow(), HWND_TOP, 0, 0, 1280, 800, 0 );
#endif
	glfwShowWindow( window );
#endif
	// initialize application
	InitRenderTarget( SCRWIDTH, SCRHEIGHT );
	Surface* screen = new Surface( SCRWIDTH, SCRHEIGHT );
	app = new Renderer();
	app->screen = screen;
	app->Init();
	// prep imgui
	ImGui::CreateContext();
	ImGui_ImplGlfw_InitForOpenGL( window, true );
	ImGui_ImplOpenGL3_Init( 0 );
	ImGui::StyleColorsDark();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = "./imgui.ini";
	// done, enter main loop
	// basic shader: copy the render target to the window
	Shader* shader = new Shader(
		"#version 330\nin vec4 p;\nout vec2 u;void main(){u=vec2((p.x+1)/2,1-(p.y+1)/2);gl_Position=vec4(p.x,p.y,1,1);}",
		"#version 330\nuniform sampler2D c;in vec2 u;out vec4 f;void main(){f=texture(c,u);}", true );
	float deltaTime = 0;
	static int frameNr = 0;
	static Timer timer;
	while (!glfwWindowShouldClose( window ))
	{
		deltaTime = min( 500.0f, 1000.0f * timer.elapsed() );
		timer.reset();
		app->Tick( deltaTime );
		// send the rendering result to the screen using OpenGL
		if (frameNr++ > 1)
		{
			if (app->screen) renderTarget->CopyFrom( app->screen );
			shader->Bind();
			shader->SetInputTexture( 0, "c", renderTarget );
			DrawQuad();
			shader->Unbind();
			// update imgui
			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplGlfw_NewFrame();
			ImGui::NewFrame();
			app->uiUpdated = true;
			app->UI(); // app->uiUpdated will be false if Render::UI() was not implemented
			if (app->uiUpdated)
			{
				ImGui::Render();
				ImGui_ImplOpenGL3_RenderDrawData( ImGui::GetDrawData() );
				int display_w, display_h;
				glfwGetFramebufferSize( window, &display_w, &display_h );
				glViewport( 0, 0, display_w, display_h );
			}
			// finalize frame
			glfwSwapBuffers( window );
			glfwPollEvents();
		}
		if (!running) break;
	}
	// close down
	app->Shutdown();
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	glfwDestroyWindow( window );
	glfwTerminate();
	return 0;
}

// Helper functions
bool FileIsNewer( const char* file1, const char* file2 )
{
	struct stat f1;
	struct stat f2;

	auto ret = stat( file1, &f1 );
	FATALERROR_IF( ret, "File %s not found!", file1 );

	if (stat( file2, &f2 )) return true; // second file does not exist

#ifdef _MSC_VER
	return f1.st_mtime >= f2.st_mtime;
#else
	if (f1.st_mtim.tv_sec >= f2.st_mtim.tv_sec)
		return true;
	return f1.st_mtim.tv_nsec >= f2.st_mtim.tv_nsec;
#endif
}

bool FileExists( const char* f )
{
	ifstream s( f );
	return s.good();
}

bool RemoveFile( const char* f )
{
	if (!FileExists( f )) return false;
	return !remove( f );
}

uint FileSize( string filename )
{
	ifstream s( filename );
	return s.good();
}

string TextFileRead( const char* _File )
{
	ifstream s( _File );
	string str( (istreambuf_iterator<char>( s )), istreambuf_iterator<char>() );
	s.close();
	return str;
}

int LineCount( const string s )
{
	const char* p = s.c_str();
	int lines = 0;
	while (*p) if (*p++ == '\n') lines++;
	return lines;
}

void TextFileWrite( const string& text, const char* _File )
{
	ofstream s( _File, ios::binary );
	int len = (int)text.size();
	s.write( (const char*)&len, sizeof( len ) );
	s.write( text.c_str(), len );
}

// Minimal OpenGL loader: only the functions used by the template and by
// imgui's OpenGL3 backend. glad.h declares the function pointers; we define
// and load just these.
#define TMPL_GL_FUNCTIONS( X ) \
	X( glActiveTexture ) X( glAttachShader ) X( glBindAttribLocation ) X( glBindBuffer ) \
	X( glBindTexture ) X( glBindVertexArray ) X( glBufferData ) X( glCompileShader ) \
	X( glCreateProgram ) X( glCreateShader ) X( glDeleteProgram ) X( glDeleteShader ) \
	X( glDeleteTextures ) X( glDetachShader ) X( glDisable ) X( glDrawArrays ) \
	X( glEnableVertexAttribArray ) X( glGenBuffers ) X( glGenTextures ) X( glGenVertexArrays ) \
	X( glGetError ) X( glGetProgramInfoLog ) X( glGetShaderInfoLog ) X( glGetTexImage ) \
	X( glGetUniformLocation ) X( glLinkProgram ) X( glShaderSource ) X( glTexImage2D ) \
	X( glTexParameteri ) X( glUniform1f ) X( glUniform1i ) X( glUniform1ui ) \
	X( glUniformMatrix4fv ) X( glUseProgram ) X( glVertexAttribPointer ) X( glViewport ) \
	/* imgui_impl_opengl3 */ \
	X( glBindSampler ) X( glBlendEquation ) X( glBlendEquationSeparate ) X( glBlendFuncSeparate ) \
	X( glBufferSubData ) X( glDeleteBuffers ) X( glDeleteVertexArrays ) X( glDrawElements ) \
	X( glDrawElementsBaseVertex ) X( glEnable ) X( glGetAttribLocation ) X( glGetIntegerv ) \
	X( glGetProgramiv ) X( glGetShaderiv ) X( glGetString ) X( glGetStringi ) \
	X( glIsEnabled ) X( glPixelStorei ) X( glPolygonMode ) X( glScissor )
#define TMPL_GL_DEFINE( name ) decltype(glad_##name) glad_##name = 0;
TMPL_GL_FUNCTIONS( TMPL_GL_DEFINE )
int gladLoadGL()
{
	int ok = 1;
#define TMPL_GL_LOAD( name ) if (!(glad_##name = (decltype(glad_##name))glfwGetProcAddress( #name ))) \
	fprintf( stderr, "OpenGL function %s not found\n", #name ), ok = 0;
	TMPL_GL_FUNCTIONS( TMPL_GL_LOAD )
	return ok;
}
