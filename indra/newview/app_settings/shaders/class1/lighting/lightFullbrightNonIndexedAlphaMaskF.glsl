/** 
 * @file lightFullbrightNonIndexedAlphaMaskF.glsl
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
out vec4 frag_color;
#else
#define frag_color gl_FragColor
#endif

uniform float minimum_alpha;
uniform float texture_gamma;

vec3 fullbrightAtmosTransport(vec3 light);
vec3 fullbrightScaleSoftClip(vec3 light);

uniform sampler2D diffuseMap;

VARYING vec4 vertex_color;
VARYING vec2 vary_texcoord0;

#ifdef ALLYN_POS
uniform int allyn_loading;
void allynCapture();
vec4 allynApply(vec4 c);
#endif

void fullbright_lighting()
{
#ifdef ALLYN_POS
	allynCapture();
#endif
	vec4 color = texture2D(diffuseMap,vary_texcoord0.xy);
#ifdef ALLYN_POS
	if ((allyn_loading - (allyn_loading / 2) * 2) != 0)
	{
		if (color.a < minimum_alpha)
		{
			discard;
		}
		frag_color = allynApply(color);
		return;
	}
#endif
	color *= vertex_color;

	if (color.a < minimum_alpha)
	{
		discard;
	}
	
	color.rgb = pow(color.rgb, vec3(texture_gamma));
	color.rgb = fullbrightAtmosTransport(color.rgb);
	
	color.rgb = fullbrightScaleSoftClip(color.rgb);

	color.rgb = pow(color.rgb, vec3(1.0/texture_gamma));

#ifdef ALLYN_POS
	color = allynApply(color);
#endif

	frag_color = color;
}

