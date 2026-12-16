// PlayStation Vita UI button icons and controls schematic shaders.
// Clean-room procedural textures under ui/vita/*.tga.
// Also provides compatibility aliases for legacy Xbox shader names referenced
// in C++ message boxes (cl_ui.cpp) and non-English URC menus so zero Xbox or
// missing icons can ever appear on PlayStation Vita.

ui/vita/btn_cross
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_cross.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_circle
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_circle.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_square
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_square.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_triangle
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_triangle.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_dpad
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_dpad.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_l
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_l.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_r
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_r.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_start
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_start.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_select
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_select.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_lstick
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_lstick.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/btn_rstick
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_rstick.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

ui/vita/controls_vita
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/controls_vita.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

// Legacy compatibility aliases for C++ UI_DrawMessageBox (src/qcommon/cl_ui.cpp)
// and non-INT locale menus: redirect any legacy button request to PlayStation Vita icons.

a_button_xbox
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_cross.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

b_button_xbox
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_circle.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

x_button_xbox
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_square.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

y_button_xbox
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_triangle.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

dpad_xbox
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/btn_dpad.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}

controls_xbox
{
	nopicmip
	nomipmaps
	force32bit
	surfaceparm nolightmap
	{
		nodepthtest
		clampmap ui/vita/controls_vita.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen global
		alphaGen global
	}
}
