/**
 * @file allynForwardF.glsl
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Copyright (C) 2026 - Allyn Viewer
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public License
 * as published by the Free Software Foundation; version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *
 * $/LicenseInfo$
 */

uniform float allyn_time;
uniform int allyn_loading;
VARYING vec3 vary_allyn_pos;
VARYING vec3 vary_allyn_nrm;
vec3 allynGrad(float g)
{
	vec3 a = vec3(0.369, 0.918, 0.831);
	vec3 b = vec3(0.506, 0.549, 0.973);
	vec3 c = vec3(0.545, 0.361, 0.965);
	float u = clamp(g, 0.0, 1.0) * 2.0;
	if (u < 1.0)
	{
		return mix(a, b, u);
	}
	return mix(b, c, u - 1.0);
}
float allynHash(vec3 p)
{
	return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}
vec3 allyn_fw_p;
vec3 allyn_fw_n;
float allyn_line;
void allynCapture()
{
	allyn_fw_p = fwidth(vary_allyn_pos);
	allyn_fw_n = fwidth(vary_allyn_nrm);
}
float allynLines(vec3 p, vec3 n, float step)
{
	vec3 fw = max(allyn_fw_p / step, vec3(1e-5));
	vec3 q = abs(fract(p / step - 0.5) - 0.5);
	vec3 l = vec3(1.0) - smoothstep(fw * 0.5, fw * 1.5, q);
	vec3 along = vec3(1.0) - smoothstep(vec3(0.75), vec3(0.95), abs(n));
	vec3 dense = vec3(1.0) - smoothstep(vec3(0.12), vec3(0.35), fw);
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
	float lines = max(allynLines(p, n, 0.125), 0.35 * allynLines(p, n, 0.03125));
	allyn_line = lines;
	float shimmer = 0.8 + 0.2 * sin(t * 5.0 + allynHash(floor(p / 0.25)) * 6.2831853);
	float climb = exp(-pow((fract(h - t * 0.45) - 0.5) * 7.0, 2.0));
	float rim = pow(clamp(length(allyn_fw_n) * 1.4, 0.0, 1.0), 2.0);
	vec3 body = col * 0.08 + tint * (0.035 + 0.05 * climb);
	return 0.5 * (body + tint * (lines * (1.0 + 1.6 * climb) * shimmer + rim * 0.6));
}
vec4 allynShade(vec4 c)
{
	c.rgb = allynHolo(c.rgb);
	float keep = c.a;
	if (keep < 0.004)
	{
		keep = 1.0;
	}
	c.a = keep * (0.22 + 0.78 * clamp(allyn_line, 0.0, 1.0));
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
