/** 
 * @file diffuseAlphaMaskIndexedF.glsl
 *
 * $LicenseInfo:firstyear=2011&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2011, Linden Research, Inc.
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
out vec4 frag_data[3];
#else
#define frag_data gl_FragData
#endif

VARYING vec3 vary_normal;

uniform float minimum_alpha;

VARYING vec4 vertex_color;
VARYING vec2 vary_texcoord0;

vec2 encode_normal(vec3 n);

void main() 
{
	vec4 col = diffuseLookup(vary_texcoord0.xy);
	float allyn_fb = 0.0;
	if (allynHere())
	{
		if (allyn_src_a < minimum_alpha)
		{
			discard;
		}
		allyn_fb = 1.0;
	}
	else
	{
		col *= vertex_color;
		if (col.a < minimum_alpha)
		{
			discard;
		}
	}

	vec3 spec = vec3(0.0);
	float gloss = 0.0;
	float env = 0.0;
	vec3 rgb = col.rgb;
	
	frag_data[0] = vec4(rgb, allyn_fb);
	frag_data[1] = vec4(spec, gloss);
	vec3 nvn = normalize(vary_normal);
	frag_data[2] = vec4(encode_normal(nvn.xyz), env, allyn_fb > 0.5 ? 0.1 : 0.0);
}
