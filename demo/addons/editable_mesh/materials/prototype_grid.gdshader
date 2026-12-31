shader_type spatial;

uniform vec3 base_color : source_color = vec3(0.36, 0.38, 0.41);
uniform vec3 line_color : source_color = vec3(0.85, 0.87, 0.9);
uniform float roughness : hint_range(0.0, 1.0) = 0.85;

group_uniforms grid;
uniform float cell_size : hint_range(0.1, 10.0, 0.1) = 1.0;
uniform int subdivisions : hint_range(1, 10) = 4;
uniform int major_every : hint_range(2, 20) = 10;
uniform float checker : hint_range(0.0, 0.5) = 0.08;
uniform bool world_space = true;

group_uniforms numbers;
uniform bool show_numbers = true;
uniform float number_size : hint_range(0.05, 0.5) = 0.13;
uniform float number_strength : hint_range(0.0, 1.0) = 0.75;

varying vec3 grid_position;
varying vec3 grid_normal;

// 3 x 5 pixels, top left pixel in the highest bit: 0-9, minus, point, gap.
const int GLYPHS[13] = {31599, 11415, 29671, 29647, 23497, 31183, 31215, 29257, 31727, 31695, 448, 2, 0};
const int GLYPH_MINUS = 10;
const int GLYPH_POINT = 11;
const int GLYPH_GAP = 12;

void vertex() {
	if (world_space) {
		grid_position = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
		grid_normal = MODEL_NORMAL_MATRIX * NORMAL;
	} else {
		vec3 node_scale = vec3(length(MODEL_MATRIX[0].xyz), length(MODEL_MATRIX[1].xyz), length(MODEL_MATRIX[2].xyz));
		grid_position = VERTEX * node_scale;
		grid_normal = NORMAL / max(node_scale, vec3(0.0001));
	}
}

float grid_lines(vec2 coordinate, float width) {
	vec2 pixel = max(fwidth(coordinate), vec2(0.00001));
	vec2 drawn_width = clamp(vec2(width), pixel, vec2(0.5));
	vec2 softness = pixel * 1.5;
	vec2 nearest = abs(fract(coordinate - 0.5) - 0.5);
	vec2 line = 1.0 - smoothstep(drawn_width * 0.5 - softness * 0.5, drawn_width * 0.5 + softness * 0.5, nearest);
	line *= clamp(vec2(width) / drawn_width, 0.0, 1.0);
	line = mix(line, vec2(width), clamp(pixel * 2.0 - 1.0, 0.0, 1.0));
	return mix(line.x, 1.0, line.y);
}

int digit_count(int value) {
	int count = 1;
	while (value >= 10) {
		value /= 10;
		count++;
	}
	return count;
}

int number_length(int tenths, bool decimals) {
	return digit_count(abs(tenths) / 10) + (tenths < 0 ? 1 : 0) + (decimals ? 2 : 0);
}

int number_glyph(int tenths, bool decimals, int index) {
	if (tenths < 0) {
		if (index == 0) {
			return GLYPH_MINUS;
		}
		index--;
	}
	int whole = abs(tenths) / 10;
	int count = digit_count(whole);
	if (index == count) {
		return GLYPH_POINT;
	}
	if (index > count) {
		return abs(tenths) % 10;
	}
	for (int skip = index + 1; skip < count; skip++) {
		whole /= 10;
	}
	return whole % 10;
}

float label(vec2 point, ivec2 tenths, bool decimals) {
	ivec2 pixel = ivec2(floor(point));
	if (pixel.x < 0 || pixel.y < 0 || pixel.y > 4 || pixel.x % 4 == 3) {
		return 0.0;
	}
	int index = pixel.x / 4;
	int first_length = number_length(tenths.x, decimals);
	int glyph;
	if (index < first_length) {
		glyph = number_glyph(tenths.x, decimals, index);
	} else if (index == first_length) {
		glyph = GLYPH_GAP;
	} else if (index <= first_length + number_length(tenths.y, decimals)) {
		glyph = number_glyph(tenths.y, decimals, index - first_length - 1);
	} else {
		return 0.0;
	}
	return float((GLYPHS[glyph] >> (pixel.y * 3 + 2 - pixel.x % 4)) & 1);
}

void fragment() {
	// Keeps the numbers from being mirrored.
	vec3 facing = abs(grid_normal);
	vec2 plane;
	vec2 direction = vec2(1.0);
	if (facing.y >= facing.x && facing.y >= facing.z) {
		direction.y = grid_normal.y > 0.0 ? -1.0 : 1.0;
		plane = grid_position.xz * direction;
	} else if (facing.x >= facing.z) {
		direction.x = grid_normal.x > 0.0 ? -1.0 : 1.0;
		plane = grid_position.zy * direction;
	} else {
		direction.x = grid_normal.z > 0.0 ? 1.0 : -1.0;
		plane = grid_position.xy * direction;
	}

	vec2 cells = plane / cell_size;
	vec2 cell = floor(cells);
	float spread = max(fwidth(cells.x), fwidth(cells.y));

	float odd = mod(cell.x + cell.y, 2.0) * 2.0 - 1.0;
	vec3 color = base_color * (1.0 + odd * checker * (1.0 - smoothstep(0.2, 0.7, spread)));

	float fine = subdivisions > 1 ? grid_lines(cells * float(subdivisions), 0.03) * 0.22 : 0.0;
	float normal_lines = grid_lines(cells, 0.022) * 0.7;
	float major = grid_lines(cells / float(major_every), 0.006);
	color = mix(color, line_color, max(max(fine, normal_lines), major));

	if (show_numbers) {
		float pixel_size = number_size / 5.0;
		float visible = 1.0 - smoothstep(0.6, 1.4, spread / pixel_size);
		if (visible > 0.0) {
			bool decimals = abs(cell_size - round(cell_size)) > 0.001;
			ivec2 tenths = ivec2(round(cell * cell_size * direction * 10.0));
			vec2 point = (cells - cell - vec2(0.05)) / pixel_size;
			vec2 across = dFdx(cells) / pixel_size;
			vec2 down = dFdy(cells) / pixel_size;
			float ink = 0.0;
			for (int sample_index = 0; sample_index < 4; sample_index++) {
				vec2 offset = vec2(float(sample_index % 2), float(sample_index / 2)) * 0.5 - 0.25;
				ink += label(point + across * offset.x + down * offset.y, tenths, decimals) * 0.25;
			}
			color = mix(color, line_color, ink * visible * number_strength);
		}
	}

	ALBEDO = color;
	ROUGHNESS = roughness;
}
