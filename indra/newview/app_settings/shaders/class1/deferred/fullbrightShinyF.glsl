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
uniform vec3 allyn_cam;
uniform vec3 allyn_span;
float allyn_cover;
VARYING vec3 vary_allyn_pos;
VARYING vec3 vary_allyn_nrm;
vec3 allynGrad(float g)
{
	float u = clamp(g, 0.0, 1.0);
	float s = u * u * (3.0 - 2.0 * u);
	vec3 purple = vec3(0.50, 0.11, 0.84);
	vec3 sky = vec3(0.529, 0.808, 0.922);
	return mix(purple, sky, s);
}
float allynHash(vec3 p)
{
	return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}
float allynLines(vec3 p, vec3 n, vec3 fw, float gap)
{
	vec3 w = max(fw / gap, vec3(1e-5));
	if (min(w.x, min(w.y, w.z)) >= 0.35) return 0.0;
	vec3 q = abs(fract(p / gap - 0.5) - 0.5);
	vec3 l = vec3(1.0) - smoothstep(w * 0.5, w * 1.5, q);
	vec3 along = vec3(1.0) - smoothstep(vec3(0.75), vec3(0.95), abs(n));
	vec3 dense = vec3(1.0) - smoothstep(vec3(0.12), vec3(0.35), w);
	vec3 m = l * along * dense;
	return max(m.x, max(m.y, m.z));
}
vec3 allynHoloCore(vec3 col, vec3 fw)
{
	vec3 p = vary_allyn_pos;
	vec3 n = normalize(vary_allyn_nrm + vec3(1e-4));
	float t = allyn_time;
	float coord = p.z;
	if (allyn_span.z < 0.5) coord = p.x;
	else if (allyn_span.z < 1.5) coord = p.y;
	float h = clamp((coord - allyn_span.x) / max(allyn_span.y, 0.04), 0.0, 1.0);
	vec3 tint = allynGrad(h);
	float lines = max(allynLines(p, n, fw, 0.125), 0.35 * allynLines(p, n, fw, 0.03125));
	float shimmer = 0.8 + 0.2 * sin(t * 5.0 + allynHash(floor(p / 0.25)) * 6.2831853);
	float climb_q = (fract(h - t * 0.45) - 0.5) * 7.0;
	float climb = exp(-climb_q * climb_q);
	vec3 v = normalize(allyn_cam - p);
	float rim = clamp(1.0 - abs(dot(n, v)), 0.0, 1.0);
	rim = rim * rim * rim;
	float glow = lines * (1.0 + 1.6 * climb) * shimmer + rim * 0.85;
	vec3 body = tint * (0.50 + 0.20 * climb);
	allyn_cover = clamp(0.72 + glow * 0.55, 0.72, 1.0);
#ifndef ALLYN_BLEND
	if (allyn_cover < fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))))) discard;
#endif
	return body + tint * glow * 0.75 + col * 0.06;
}
vec3 allynHolo(vec3 col)
{
	return allynHoloCore(col, max(fwidth(vary_allyn_pos), vec3(1e-5)));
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

