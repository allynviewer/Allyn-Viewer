/** 
 * @file fullbrightF.glsl
 *
 * $LicenseInfo:firstyear=2007&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2007, Linden Research, Inc.
 * Modifications Copyright (C) 2026 - Allyn Viewer
 * 
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 * 
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 * 
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 * 
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */
 


#ifdef DEFINE_GL_FRAGCOLOR
out vec4 frag_color;
#else
#define frag_color gl_FragColor
#endif

#if !HAS_DIFFUSE_LOOKUP
uniform sampler2D diffuseMap;
#endif

VARYING vec3 vary_position;
VARYING vec4 vertex_color;
VARYING vec2 vary_texcoord0;

vec3 srgb_to_linear(vec3 cs);
vec3 linear_to_srgb(vec3 cl);

vec3 fullbrightAtmosTransportDeferred(vec3 light)
{
	return light;
}

vec3 fullbrightScaleSoftClipDeferred(vec3 light)
{
	//soft clip effect:
	return light;
}

#ifdef HAS_ALPHA_MASK
uniform float minimum_alpha;
#endif

#if !HAS_DIFFUSE_LOOKUP && defined(ALLYN_POS)
uniform float allyn_time;
uniform int allyn_loading;
VARYING vec3 vary_allyn_pos;
VARYING vec3 vary_allyn_nrm;
vec3 allynGrad(float g)
{
	vec3 purple = vec3(0.64, 0.16, 0.98);
	vec3 gold = vec3(1.0, 0.76, 0.18);
	vec3 p = vary_allyn_pos;
	float cell = fract(dot(floor(p / 0.25), vec3(0.37, 0.17, 0.53)) + g);
	float yline = 1.0 - smoothstep(0.0, 0.08, abs(fract(p.y / 0.25 - 0.5) - 0.5));
	return mix(purple, gold, max(step(0.5, cell), yline));
}
float allynHash(vec3 p)
{
	return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}
float allynLines(vec3 p, vec3 n, float step)
{
	vec3 fw = max(fwidth(p) / step, vec3(1e-5));
	vec3 q = abs(fract(p / step - 0.5) - 0.5);
	vec3 l = vec3(1.0) - smoothstep(fw * 0.5, fw * 1.5, q);
	vec3 along = vec3(1.0) - smoothstep(vec3(0.75), vec3(0.95), abs(n));
	vec3 dense = vec3(1.0) - smoothstep(vec3(0.2), vec3(0.85), fw);
	vec3 w = l * along * dense;
	return max(w.x, max(w.y, w.z));
}
vec3 allynHolo(vec3 col)
{
	vec3 p = vary_allyn_pos;
	vec3 n = normalize(vary_allyn_nrm + vec3(1e-4));
	float t = allyn_time;
	float h = clamp(p.z * 0.5 + 0.5, 0.0, 1.0);
	vec3 tint = allynGrad(h);
	float scan_fw = max(fwidth(p).z / 0.0625, 1e-5);
	float scan_q = abs(fract(p.z / 0.0625 - 0.5) - 0.5);
	float scan = (1.0 - smoothstep(scan_fw * 0.5, scan_fw * 1.5, scan_q)) * (1.0 - smoothstep(0.25, 0.9, scan_fw));
	float lines = max(allynLines(p, n, 0.25), 0.4 * scan);
	float shimmer = 0.8 + 0.2 * sin(t * 5.0 + allynHash(floor(p / 0.25)) * 6.2831853);
	float climb = exp(-pow((fract(h - t * 0.45) - 0.5) * 7.0, 2.0));
	float rim = pow(clamp(length(fwidth(n)) * 1.4, 0.0, 1.0), 2.0);
	vec3 body = tint * (0.08 + 0.07 * climb);
	if (lines < 0.2)
	{
		if (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) > 0.05)
		{
			discard;
		}
	}
	return body + tint * (lines * (1.0 + 1.6 * climb) * shimmer + rim * 0.6);
}
vec4 allynShade(vec4 c)
{
	c.rgb = allynHolo(c.rgb);
#ifndef HAS_ALPHA_MASK
	c.a = 1.0;
#endif
	return c;
}
vec4 allynApply(vec4 c)
{
	if ((allyn_loading - (allyn_loading / 2) * 2) != 0)
	{
		c = allynShade(c);
	}
	return c;
}
#endif

#ifdef WATER_FOG
uniform vec4 waterPlane;
uniform vec4 waterFogColor;
uniform float waterFogDensity;
uniform float waterFogKS;

vec4 applyWaterFogDeferred(vec3 pos, vec4 color)
{
	//normalize view vector
	vec3 view = normalize(pos);
	float es = -(dot(view, waterPlane.xyz));

	//find intersection point with water plane and eye vector
	
	//get eye depth
	float e0 = max(-waterPlane.w, 0.0);
	
	vec3 int_v = waterPlane.w > 0.0 ? view * waterPlane.w/es : vec3(0.0, 0.0, 0.0);
	
	//get object depth
	float depth = length(pos - int_v);
		
	//get "thickness" of water
	float l = max(depth, 0.1);

	float kd = waterFogDensity;
	float ks = waterFogKS;
	vec4 kc = waterFogColor;
	
	float F = 0.98;
	
	float t1 = -kd * pow(F, ks * e0);
	float t2 = kd + ks * es;
	float t3 = pow(F, t2*l) - 1.0;
	
	float L = min(t1/t2*t3, 1.0);
	
	float D = pow(0.98, l*kd);
	
	color.rgb = color.rgb * D + kc.rgb * L;
	color.a = kc.a + color.a;
	
	return color;
}
#endif

void main() 
{
#if HAS_DIFFUSE_LOOKUP
	vec4 color = diffuseLookup(vary_texcoord0.xy);
#elif defined(ALLYN_POS)
	vec4 color = allynApply(texture2D(diffuseMap, vary_texcoord0.xy));
#else
	vec4 color = texture2D(diffuseMap, vary_texcoord0.xy);
#endif

	float final_alpha = color.a * vertex_color.a;

#ifdef HAS_ALPHA_MASK
#if HAS_DIFFUSE_LOOKUP
	if (allynHere())
	{
		if (allyn_src_a < minimum_alpha)
		{
			discard;
		}
	}
	else
#endif
	if (color.a < minimum_alpha)
	{
		discard;
	}
#endif

	bool allyn_on = false;
#if HAS_DIFFUSE_LOOKUP
	allyn_on = allynHere();
#elif defined(ALLYN_POS)
	allyn_on = (allyn_loading - (allyn_loading / 2) * 2) != 0;
#endif
	if (allyn_on)
	{
		frag_color = vec4(color.rgb, color.a);
		return;
	}
	color.rgb *= vertex_color.rgb;
	color.rgb = srgb_to_linear(color.rgb);
	color.rgb = fullbrightAtmosTransportDeferred(color.rgb);
	color.rgb = fullbrightScaleSoftClipDeferred(color.rgb);
	
	color.rgb = linear_to_srgb(color.rgb);

#ifdef WATER_FOG
	vec3 pos = vary_position;
	vec4 fogged = applyWaterFogDeferred(pos, vec4(color.rgb, final_alpha));
	color.rgb = fogged.rgb;
#ifndef HAS_ALPHA_MASK
	color.a   = fogged.a;
#endif
#else
#ifndef HAS_ALPHA_MASK
	color.a   = final_alpha;
#endif
#endif
#ifdef HAS_ALPHA_MASK
	color.a = 0.0;
#endif 

	frag_color.rgb = color.rgb;
	frag_color.a   = color.a;
}

