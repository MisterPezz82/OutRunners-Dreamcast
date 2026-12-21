/**
 *    Name:        gl_present.c
 *    Description: the picture in the window through the GPU's own shader (gl_present.h)
 *    Version:     0.2.0
 *    Created:     19-12-2026
 *    Modified:    20-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    One shader for GLSL 1.00 (OpenGL ES 2 and later) and 1.10 (OpenGL 2 and later), drawn over the window's
 *    rectangle the picture takes. SMOOTH is the window port's sharp bilinear (the picture at a whole number of
 *    times, nearest, then bilinear to its size), worked out for each pixel instead of through a picture of that
 *    size; CRT is SMOOTH times the texture of its look make_crt_overlay (main.c) makes once for the picture's
 *    size: each game row a scanline, bright in its middle and dark at its edges, the window's columns red, green
 *    and blue phosphors in turn, and the corners a little darker. (Worked out for each pixel, with its sine, the
 *    look was too much for a Raspberry Pi 4's GPU: issue 81.)
 *
 *    GL's functions come from SDL_GL_GetProcAddress (gl_functions.h).
 */
#include "gl_present.h"
#include "gl_functions.h"

#include <stdio.h>
#include <string.h>

/* ---- the shader ---- */

#define ATTRIBUTE_CORNER 0    /* (the rectangle's corner, -1 to 1: its only vertex attribute) */

static const char vertex_source[] =
	"attribute vec2 corner;\n"
	"void main()\n"
	"{\n"
	"	gl_Position = vec4(corner, 0.0, 1.0);\n"
	"}\n";

/* 'shown': the rectangle in the framebuffer (GL's, from its bottom); 'part': the picture in the texture, its texels
   (x, y, width, height); 'texels': the texture's texels for each unit of its coordinates. The window's pixel is
   found in the picture (top first, turned), then sharp bilinear: within a game pixel the texture is read at its
   middle, but for its last 1/times on each side, where the next pixel's colour comes in (the texture's bilinear) */
static const char fragment_source[] =
	"#ifdef GL_ES\n"
	"#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
	"precision highp float;\n"
	"#else\n"
	"precision mediump float;\n"
	"#endif\n"
	"#endif\n"
	"uniform sampler2D picture;\n"
	"uniform sampler2D look;\n"
	"uniform vec2 look_texels;\n"
	"uniform vec4 shown;\n"
	"uniform vec4 part;\n"
	"uniform vec2 texels;\n"
	"uniform float times;\n"
	"uniform float turned;\n"
	"uniform float crt;\n"
	"uniform float swap_red_blue;\n"
	"void main()\n"
	"{\n"
	"	vec2 place = (gl_FragCoord.xy - shown.xy) / shown.zw;\n"
	"	place.y = 1.0 - place.y;\n"
	"	if (turned > 0.5)\n"
	"		place = vec2(1.0) - place;\n"
	"	vec2 pixel = place * part.zw;\n"
	"	vec2 middle = fract(pixel) - 0.5;\n"
	"	vec2 plain = vec2(0.5 - 0.5 / times);\n"
	"	vec2 at = floor(pixel) + 0.5 + (middle - clamp(middle, -plain, plain)) * times;\n"
	"	at = clamp(at, vec2(0.5), part.zw - 0.5);\n"
	"	vec3 colour = texture2D(picture, (part.xy + at) / texels).rgb;\n"
	"	if (swap_red_blue > 0.5)\n"
	"		colour = colour.bgr;\n"
	"	if (crt > 0.5)\n"
	"	{\n"
	"		vec3 light = texture2D(look, place * shown.zw / look_texels).rgb;\n"
	"		colour *= swap_red_blue > 0.5 ? light.bgr : light;\n"
	"	}\n"
	"	gl_FragColor = vec4(colour, 1.0);\n"
	"}\n";

static struct
{
	bool tried;
	bool ready;
	bool swap_red_blue;    /* (SDL's GLES 2 keeps an ARGB texture's bytes as RGBA, its own shader swapping them) */
	GLuint program;
	GLint shown, part, texels, times, turned, crt, swap, picture, look, look_texels;
} gl;

static GLuint compile(GLenum kind, const char *version, const char *source)
{
	const GLchar *const parts[2] = { version, source };
	const GLuint shader = glCreateShader(kind);
	GLint compiled = 0;

	glShaderSource(shader, 2, parts, NULL);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
	if (!compiled)
	{
		char log[1024] = "";

		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		fprintf(stderr, "gl: the %s shader does not build: %s\n", kind == GL_VERTEX_SHADER ? "vertex" : "fragment", log);
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}

bool gl_present_open(SDL_Renderer *renderer)
{
	const char *const name = SDL_GetRendererName(renderer);
	const bool es = name && strcmp(name, "opengles2") == 0;
	const char *const version = es ? "#version 100\n" : "#version 110\n";
	GLuint vertex, fragment;
	GLint linked = 0;

	if (gl.tried)
		return gl.ready;
	gl.tried = true;
	if (!name || (!es && strcmp(name, "opengl") != 0))
		return false;
	if (!gl_load_functions())
	{
		fprintf(stderr, "gl: the renderer's GL lacks a function the shader needs\n");
		return false;
	}
	SDL_FlushRenderer(renderer);    /* (its context the current one) */
	vertex = compile(GL_VERTEX_SHADER, version, vertex_source);
	fragment = compile(GL_FRAGMENT_SHADER, version, fragment_source);
	if (!vertex || !fragment)
		return false;
	gl.program = glCreateProgram();
	glAttachShader(gl.program, vertex);
	glAttachShader(gl.program, fragment);
	glBindAttribLocation(gl.program, ATTRIBUTE_CORNER, "corner");
	glLinkProgram(gl.program);
	glDeleteShader(vertex);
	glDeleteShader(fragment);
	glGetProgramiv(gl.program, GL_LINK_STATUS, &linked);
	if (!linked)
	{
		char log[1024] = "";

		glGetProgramInfoLog(gl.program, sizeof(log), NULL, log);
		fprintf(stderr, "gl: the shader does not link: %s\n", log);
		return false;
	}
	gl.shown = glGetUniformLocation(gl.program, "shown");
	gl.part = glGetUniformLocation(gl.program, "part");
	gl.texels = glGetUniformLocation(gl.program, "texels");
	gl.times = glGetUniformLocation(gl.program, "times");
	gl.turned = glGetUniformLocation(gl.program, "turned");
	gl.crt = glGetUniformLocation(gl.program, "crt");
	gl.swap = glGetUniformLocation(gl.program, "swap_red_blue");
	gl.picture = glGetUniformLocation(gl.program, "picture");
	gl.look = glGetUniformLocation(gl.program, "look");
	gl.look_texels = glGetUniformLocation(gl.program, "look_texels");
	gl.swap_red_blue = es;
	gl.ready = true;
	fprintf(stderr, "gl: the picture through the GPU's shader (%s)\n", name);
	return true;
}

/* The state of GL's the drawing changes, as it was */
typedef struct gl_state
{
	GLint program, active, texture, buffer, viewport[4], min_filter, mag_filter;
	GLboolean scissor, blend;
	GLint enabled, size, type, normalized, stride, attribute_buffer;
	void *pointer;
	uint32_t others;    /* (the other vertex attributes' arrays that were on, 1 to 31: one bit each) */
	GLuint look;        /* CRT's look on the second texture unit, 0 for none, and that unit's texture */
	GLint look_unit_texture, look_min_filter, look_mag_filter;
} gl_state;

static void keep_state(gl_state *state, GLuint texture, GLuint look)
{
	glGetIntegerv(GL_CURRENT_PROGRAM, &state->program);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &state->active);
	glActiveTexture(GL_TEXTURE0);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &state->texture);
	glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &state->buffer);
	glGetIntegerv(GL_VIEWPORT, state->viewport);
	state->scissor = glIsEnabled(GL_SCISSOR_TEST);
	state->blend = glIsEnabled(GL_BLEND);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &state->enabled);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_SIZE, &state->size);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_TYPE, &state->type);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &state->normalized);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &state->stride);
	glGetVertexAttribiv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &state->attribute_buffer);
	glGetVertexAttribPointerv(ATTRIBUTE_CORNER, GL_VERTEX_ATTRIB_ARRAY_POINTER, &state->pointer);
	/* The renderer's own vertex attributes' arrays go off while this draws (SDL's for OpenGL ES leaves its colour's
	   and its texture's corner's on, in its buffer of a few vertices): this draws only from ATTRIBUTE_CORNER, and a
	   GPU's driver reads every array that is on for every vertex drawn, past that buffer's end with the sprites'
	   thousands (NVIDIA's for OpenGL ES read it on the processor, and the game ended when the memory after it was
	   not there). They are put back as they were. */
	state->others = 0;
	{
		GLint most = 0;

		glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &most);
		for (GLint index = 1; index < most && index < 32; index++)
		{
			GLint on = 0;

			glGetVertexAttribiv((GLuint)index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &on);
			if (on)
			{
				state->others |= (uint32_t)1 << index;
				glDisableVertexAttribArray((GLuint)index);
			}
		}
	}
	state->look = look;
	if (look)
	{
		glActiveTexture(GL_TEXTURE1);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &state->look_unit_texture);
		glBindTexture(GL_TEXTURE_2D, look);
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &state->look_min_filter);
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &state->look_mag_filter);
		glActiveTexture(GL_TEXTURE0);
	}
	glBindTexture(GL_TEXTURE_2D, texture);
	glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &state->min_filter);
	glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &state->mag_filter);
}

static void put_state_back(const gl_state *state)
{
	if (state->look)
	{
		glActiveTexture(GL_TEXTURE1);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, state->look_min_filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, state->look_mag_filter);
		glBindTexture(GL_TEXTURE_2D, (GLuint)state->look_unit_texture);
		glActiveTexture(GL_TEXTURE0);
	}
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, state->min_filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, state->mag_filter);
	glBindTexture(GL_TEXTURE_2D, (GLuint)state->texture);
	glActiveTexture((GLenum)state->active);
	glBindBuffer(GL_ARRAY_BUFFER, (GLuint)state->attribute_buffer);
	glVertexAttribPointer(ATTRIBUTE_CORNER, state->size, (GLenum)state->type, (GLboolean)state->normalized,
		state->stride, state->pointer);
	if (!state->enabled)
		glDisableVertexAttribArray(ATTRIBUTE_CORNER);
	for (GLuint index = 1; index < 32; index++)
		if (state->others & (uint32_t)1 << index)
			glEnableVertexAttribArray(index);
	glBindBuffer(GL_ARRAY_BUFFER, (GLuint)state->buffer);
	if (state->scissor)
		glEnable(GL_SCISSOR_TEST);
	if (state->blend)
		glEnable(GL_BLEND);
	glViewport(state->viewport[0], state->viewport[1], state->viewport[2], state->viewport[3]);
	glUseProgram((GLuint)state->program);
}

/* The texture's GL number, and its texels for each unit of its coordinates */
static GLuint texture_number(SDL_Texture *texture, float *texels_x, float *texels_y)
{
	const SDL_PropertiesID properties = SDL_GetTextureProperties(texture);
	const bool es = gl.swap_red_blue;
	const Sint64 number = SDL_GetNumberProperty(properties,
		es ? SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER : SDL_PROP_TEXTURE_OPENGL_TEXTURE_NUMBER, 0);
	const Sint64 target = SDL_GetNumberProperty(properties,
		es ? SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_TARGET_NUMBER : SDL_PROP_TEXTURE_OPENGL_TEXTURE_TARGET_NUMBER, 0);
	const float most_x = es ? 1.0f : SDL_GetFloatProperty(properties, SDL_PROP_TEXTURE_OPENGL_TEX_W_FLOAT, 1.0f);
	const float most_y = es ? 1.0f : SDL_GetFloatProperty(properties, SDL_PROP_TEXTURE_OPENGL_TEX_H_FLOAT, 1.0f);
	float width = 0.0f, height = 0.0f;

	if (target != GL_TEXTURE_2D || !SDL_GetTextureSize(texture, &width, &height) || most_x <= 0.0f || most_y <= 0.0f)
		return 0;    /* (a rectangle texture, GL without textures of any size: a shader of its own) */
	*texels_x = width / most_x;
	*texels_y = height / most_y;
	return (GLuint)number;
}

bool gl_present_draw(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *from, const SDL_Rect *to,
	bool turned, gl_present_look look, SDL_Texture *crt_look)
{
	static const GLfloat corners[] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
	int out_width = 0, out_height = 0;
	float texels_x = 0.0f, texels_y = 0.0f, look_texels_x = 1.0f, look_texels_y = 1.0f;
	GLuint number, look_number = 0;
	gl_state state;
	int bottom;

	if (!gl.ready || to->w <= 0 || to->h <= 0 || from->w <= 0 || from->h <= 0)
		return false;
	SDL_FlushRenderer(renderer);
	if (!SDL_GetCurrentRenderOutputSize(renderer, &out_width, &out_height))
		return false;
	number = texture_number(texture, &texels_x, &texels_y);
	if (!number)
		return false;
	if (look == GL_PRESENT_CRT)
	{
		float width = 0.0f, height = 0.0f;

		if (!crt_look || !SDL_GetTextureSize(crt_look, &width, &height) || (int)width != to->w
			|| (int)height != to->h)
			return false;
		look_number = texture_number(crt_look, &look_texels_x, &look_texels_y);
		if (!look_number)
			return false;
	}
	keep_state(&state, number, look_number);
	bottom = out_height - (to->y + to->h);
	glUseProgram(gl.program);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glUniform1i(gl.picture, 0);
	glUniform1i(gl.look, 1);
	glUniform2f(gl.look_texels, look_texels_x, look_texels_y);
	if (look_number)
	{
		glActiveTexture(GL_TEXTURE1);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glActiveTexture(GL_TEXTURE0);
	}
	glUniform4f(gl.shown, (GLfloat)to->x, (GLfloat)bottom, (GLfloat)to->w, (GLfloat)to->h);
	glUniform4f(gl.part, (GLfloat)from->x, (GLfloat)from->y, (GLfloat)from->w, (GLfloat)from->h);
	glUniform2f(gl.texels, texels_x, texels_y);
	glUniform1f(gl.times, (GLfloat)SDL_max(1, SDL_min(to->w / from->w, to->h / from->h)));
	glUniform1f(gl.turned, turned ? 1.0f : 0.0f);
	glUniform1f(gl.crt, look == GL_PRESENT_CRT ? 1.0f : 0.0f);
	glUniform1f(gl.swap, gl.swap_red_blue ? 1.0f : 0.0f);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_BLEND);
	glViewport(to->x, bottom, to->w, to->h);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glVertexAttribPointer(ATTRIBUTE_CORNER, 2, GL_FLOAT, GL_FALSE, 0, corners);
	glEnableVertexAttribArray(ATTRIBUTE_CORNER);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	put_state_back(&state);
	return true;
}
