/** 
 * @file fullbrightShinyF.glsl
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

#ifndef diffuseLookup
uniform sampler2D diffuseMap;
#endif

VARYING vec4 vertex_color;
VARYING vec2 vary_texcoord0;
VARYING vec3 vary_texcoord1;

uniform samplerCube environmentMap;

vec3 fullbrightShinyAtmosTransport(vec3 light);
vec3 fullbrightScaleSoftClip(vec3 light);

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
	c.a = 1.0;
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

void main()
{
#if HAS_DIFFUSE_LOOKUP
	vec4 color = diffuseLookup(vary_texcoord0.xy);
	if (allynHere())
	{
		color.a = 0.0;
		frag_color = color;
		return;
	}
#else
	vec4 color = texture2D(diffuseMap, vary_texcoord0.xy);
#endif

	
	color.rgb *= vertex_color.rgb;
	
	vec3 envColor = textureCube(environmentMap, vary_texcoord1.xyz).rgb;	
	color.rgb = mix(color.rgb, envColor.rgb, vertex_color.a);

	color.rgb = pow(color.rgb,vec3(2.2f,2.2f,2.2f));
	
	color.rgb = fullbrightShinyAtmosTransport(color.rgb);
	color.rgb = fullbrightScaleSoftClip(color.rgb);

	color.a = 0.0;

	color.rgb = pow(color.rgb, vec3(1.0/2.2));

#if !HAS_DIFFUSE_LOOKUP && defined(ALLYN_POS)
	color = allynApply(color);
#endif

	frag_color = color;
}

