
#include <obs-module.h>
#include "multi-canvas-source.h"

struct multi_canvas_info {
	obs_source_t *source;
	uint32_t width;
	uint32_t height;
	DARRAY(obs_canvas_t *) canvas;
	DARRAY(uint32_t) widths;
	DARRAY(uint32_t) heights;
};

const char *multi_canvas_get_name(void *type_data)
{
	UNUSED_PARAMETER(type_data);
	return "vertical_multi_canvas";
}

void *multi_canvas_create(obs_data_t *settings, obs_source_t *source)
{
	UNUSED_PARAMETER(settings);
	struct multi_canvas_info *multi_canvas = bzalloc(sizeof(struct multi_canvas_info));
	multi_canvas->source = source;
	return multi_canvas;
}

void multi_canvas_destroy(void *data)
{
	struct multi_canvas_info *mc = data;
	obs_enter_graphics();
	da_free(mc->canvas);
	da_free(mc->widths);
	da_free(mc->heights);
	obs_leave_graphics();
	bfree(data);
}

bool view_get_width(void *data, struct obs_video_info *ovi)
{
	uint32_t *width = data;
	if (ovi->base_width > *width)
		*width = ovi->base_width;
	return true;
}

bool view_get_height(void *data, struct obs_video_info *ovi)
{
	uint32_t *height = data;
	if (ovi->base_height > *height)
		*height = ovi->base_height;
	return true;
}

static void multi_canvas_video_render(void *data, gs_effect_t *effect)
{
	UNUSED_PARAMETER(effect);
	struct multi_canvas_info *mc = data;
	gs_matrix_push();
	obs_render_main_texture();

	struct obs_video_info ovi;
	obs_get_video_info(&ovi);
	gs_matrix_translate3f((float)ovi.base_width, 0.0f, 0.0f);

	for (size_t i = 0; i < mc->canvas.num; i++) {
		obs_render_canvas_texture(mc->canvas.array[i]);
		gs_matrix_translate3f((float)mc->widths.array[i], 0.0f, 0.0f);
	}
	gs_matrix_pop();
}

uint32_t multi_canvas_get_width(void *data)
{
	struct multi_canvas_info *mc = data;
	return mc->width;
}

uint32_t multi_canvas_get_height(void *data)
{
	struct multi_canvas_info *mc = data;
	return mc->height;
}

void multi_canvas_update_size(struct multi_canvas_info *mc)
{
	struct obs_video_info ovi;
	obs_get_video_info(&ovi);
	uint32_t width = ovi.base_width;
	uint32_t height = ovi.base_height;

	for (size_t i = 0; i < mc->widths.num; i++) {
		width += mc->widths.array[i];
		if (mc->heights.array[i] > height)
			height = mc->heights.array[i];
	}
	mc->width = width;
	mc->height = height;
}

void multi_canvas_source_add_canvas(void *data, obs_canvas_t *canvas, uint32_t width, uint32_t height)
{
	struct multi_canvas_info *mc = data;
	for (size_t i = 0; i < mc->canvas.num; i++) {
		if (mc->canvas.array[i] == canvas)
			return;
	}
	/* The render thread iterates these arrays: only change them while holding the graphics lock */
	obs_enter_graphics();
	da_push_back(mc->widths, &width);
	da_push_back(mc->heights, &height);
	da_push_back(mc->canvas, &canvas);

	multi_canvas_update_size(mc);
	obs_leave_graphics();
}

void multi_canvas_source_remove_canvas(void *data, obs_canvas_t *canvas)
{
	struct multi_canvas_info *mc = data;
	obs_enter_graphics();
	for (size_t i = 0; i < mc->canvas.num; i++) {
		if (mc->canvas.array[i] == canvas) {
			da_erase(mc->canvas, i);
			da_erase(mc->widths, i);
			da_erase(mc->heights, i);
			break;
		}
	}
	multi_canvas_update_size(mc);
	obs_leave_graphics();
}

struct obs_source_info multi_canvas_source = {
	.id = "vertical_multi_canvas_source",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CAP_DISABLED | OBS_SOURCE_CUSTOM_DRAW,
	.get_name = multi_canvas_get_name,
	.create = multi_canvas_create,
	.destroy = multi_canvas_destroy,
	.video_render = multi_canvas_video_render,
	.get_width = multi_canvas_get_width,
	.get_height = multi_canvas_get_height,
};
