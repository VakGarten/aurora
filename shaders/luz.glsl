// Mapa de luz. Cada foco soma sua cor em três alvos: o do chão, com sombras de paredes
// e troncos; o dos personagens, sem elas; e a direção de onde a luz vem, para o relevo.
layout(binding = 0) uniform sampler2D shadow_map;   // uma linha por foco: distância da parede em cada direção

float falloff(float d) {
	if (d < 0.35) return mix(1.0, 0.52, d / 0.35);
	if (d < 0.70) return mix(0.52, 0.13, (d - 0.35) / 0.35);
	return mix(0.13, 0.0, sat((d - 0.70) / 0.30));
}

// fx.x = linha no mapa de sombras (-1 sem sombra), fx.y = alcance em unidades
void ps_luz() {
	float far = length(uv);
	if (far > 1.0) discard;
	vec3 c = color.rgb * falloff(far);
	float lit = 1.0;
	if (fx.x >= 0.0 && sw_shadow > 0.5) {
		const int WIDE = 512;
		float dist = far * fx.y;
		float at = atan(uv.y, uv.x) / 6.2831853 * float(WIDE);
		float soft = clamp(1.6 / max(dist, 6.0), 0.006, 0.12) / 6.2831853 * float(WIDE);   // borda macia
		float sum = 0.0;
		for (int k = -3; k <= 3; k++) {
			int a = int(floor(at + float(k) * soft * 0.5 + float(WIDE))) % WIDE;
			sum += dist < texelFetch(shadow_map, ivec2(a, int(fx.x)), 0).r + 2.5 ? 1.0 : 0.0;
		}
		lit = mix(0.15, 1.0, sum / 7.0);
	}
	o0 = vec4(c * lit, 0);
	o1 = vec4(mix(c, vec3(luma(c)), 0.35), 0);      // menos cor, para a roupa não mudar de tom
	o2 = vec4(-uv * luma(c) * lit, luma(c) * lit, 0);
}
