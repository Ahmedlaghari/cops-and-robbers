# Creates every model and material of the 3D city in Content/City. Nothing here
# is needed to play: run it only after changing how something looks.
# Delete the folder Content/City first, because models in use cannot be replaced.
#   UnrealEditor-Cmd.exe CopsAndRobbers.uproject -run=pythonscript
#       -script="<full path to this file>"
#       -EnablePlugins=PythonScriptPlugin,GeometryScripting
# The sports car is not made here. It comes from Unreal's vehicle template.
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import importlib
import ModelBuilder
importlib.reload(ModelBuilder)
from ModelBuilder import GLOW, NEON, PLAIN, TINT, Model

FOLDER = "/Game/City/"
edit = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
FLOAT1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# --------------------------------------------------------------- materials


class Paint:
    """Builds one material around a piece of shader code."""

    def __init__(self, name, translucent=False, additive=False, through=False, two_sided=False):
        path = FOLDER + name
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER[:-1], unreal.Material, unreal.MaterialFactoryNew())
        self.material.set_editor_property("used_with_instanced_static_meshes", True)
        if translucent:
            self.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE if additive else unreal.BlendMode.BLEND_TRANSLUCENT)
            self.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
            self.material.set_editor_property("disable_depth_test", through)
        self.material.set_editor_property("two_sided", two_sided)
        self.row = 0
        self.inputs = []

    def node(self, kind, **settings):
        result = edit.create_material_expression(self.material, kind, -900, self.row)
        self.row += 130
        for key, value in settings.items():
            result.set_editor_property(key, value)
        return result

    def use(self, name, node, output=""):
        self.inputs.append((name, node, output))

    def number(self, name, value):
        self.use(name, self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value))

    def colour(self, name, r, g, b):
        self.use(name, self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1)))

    def per_copy(self, name, index, default):
        """A number the game gives each copy of the model."""
        self.use(name, self.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=index, const_default_value=default))

    def uv(self, name="UV", index=0):
        self.use(name, self.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=index))

    def place(self):
        world = self.node(unreal.MaterialExpressionWorldPosition)
        short = self.node(unreal.MaterialExpressionTruncateLWC)
        edit.connect_material_expressions(world, "", short, "")
        self.use("World", short)

    def time(self):
        self.use("Time", self.node(unreal.MaterialExpressionTime))

    def see_through(self, shared):
        """Makes tall things almost invisible where they hide the player's car."""
        self.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        car = self.node(unreal.MaterialExpressionCollectionParameter, collection=shared, parameter_name="Car")
        places = {}
        for name, kind in (("World", unreal.MaterialExpressionWorldPosition), ("Eye", unreal.MaterialExpressionCameraPositionWS)):
            places[name] = self.node(unreal.MaterialExpressionTruncateLWC)
            edit.connect_material_expressions(self.node(kind), "", places[name], "")
        body = self.node(unreal.MaterialExpressionCustom)
        body.set_editor_property("output_type", FLOAT1)
        body.set_editor_property("code", """
// How far this place is from the line between the eye and the car.
float3 Line = Car.xyz - Eye;
float Length = length(Line);
float Along = dot(World - Eye, Line / Length);
float Away = length(World - Eye - Line / Length * Along);
float Hides = (Along < Length - 150 ? 1 : 0) * (1 - smoothstep(330, 520, Away)) * smoothstep(210, 270, World.z);
return 1 - 0.86 * Hides - InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8) * 0.98 + 0.5;
""")
        sockets = []
        for name in ("Car", "World", "Eye"):
            socket = unreal.CustomInput()
            socket.set_editor_property("input_name", name)
            sockets.append(socket)
        body.set_editor_property("inputs", sockets)
        for name, node in (("Car", car), ("World", places["World"]), ("Eye", places["Eye"])):
            assert edit.connect_material_expressions(node, "", body, name), name
        # Shadows stay whole.
        shadow = self.node(unreal.MaterialExpressionShadowReplace)
        one = self.node(unreal.MaterialExpressionConstant, r=1.0)
        names = [str(n) for n in edit.get_material_expression_input_names(shadow)]
        assert edit.connect_material_expressions(body, "", shadow, names[0]) and edit.connect_material_expressions(one, "", shadow, names[1]), names
        assert edit.connect_material_property(shadow, "", MP.MP_OPACITY_MASK)

    def finish(self, code, outputs, first=MP.MP_BASE_COLOR):
        """`outputs` maps a name used in the code to (material property, type)."""
        body = self.node(unreal.MaterialExpressionCustom)
        body.set_editor_property("code", code)
        body.set_editor_property("output_type", FLOAT3)
        sockets = []
        for name, _, _ in self.inputs:
            socket = unreal.CustomInput()
            socket.set_editor_property("input_name", name)
            sockets.append(socket)
        body.set_editor_property("inputs", sockets)
        extra = []
        for name, (_, kind) in outputs.items():
            output = unreal.CustomOutput()
            output.set_editor_property("output_name", name)
            output.set_editor_property("output_type", kind)
            extra.append(output)
        body.set_editor_property("additional_outputs", extra)
        for name, node, output in self.inputs:
            assert edit.connect_material_expressions(node, output, body, name), name
        assert edit.connect_material_property(body, "return", first) or edit.connect_material_property(body, "", first)
        for name, (target, _) in outputs.items():
            assert edit.connect_material_property(body, name, target), name
        edit.recompile_material(self.material)
        assets.save_loaded_asset(self.material)
        return self.material


def shared_numbers():
    """Holds the place of the player's car, which the game updates."""
    path = FOLDER + "MPC_City"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    result = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "MPC_City", FOLDER[:-1], unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    car = unreal.CollectionVectorParameter()
    car.set_editor_property("parameter_name", "Car")
    car.set_editor_property("default_value", unreal.LinearColor(0, 0, -100000, 0))
    result.set_editor_property("vector_parameters", [car])
    assets.save_loaded_asset(result)
    return result


def variant(name, parent, numbers=None, colours=None):
    path = FOLDER + name
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    result = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, FOLDER[:-1], unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(result, parent)
    for key, value in (numbers or {}).items():
        edit.set_material_instance_scalar_parameter_value(result, key, value)
    for key, value in (colours or {}).items():
        edit.set_material_instance_vector_parameter_value(result, key, unreal.LinearColor(*value, 1))
    edit.update_material_instance(result)
    assets.save_loaded_asset(result)
    return result


# Random numbers and smooth noise for the shaders.
NOISE = """
struct FNoise
{
	float Hash(float2 p) { float3 q = frac(float3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
	float Smooth(float2 p)
	{
		float2 i = floor(p), f = frac(p);
		f = f * f * (3 - 2 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
	// How much of a pixel `Pixel` wide is covered by a line `Half` wide each side, `Distance` away.
	float Cover(float Distance, float Half, float Pixel)
	{
		Distance = abs(Distance);
		return saturate((min(Distance + Pixel * 0.5, Half) - max(Distance - Pixel * 0.5, -Half)) / Pixel);
	}
};
FNoise N;
"""


def model_material(shared):
    p = Paint("M_Model")
    p.see_through(shared)
    colour = p.node(unreal.MaterialExpressionVertexColor)
    p.use("Shade", colour)
    p.use("Kind", colour, "A")
    p.per_copy("R", 0, 1)
    p.per_copy("G", 1, 1)
    p.per_copy("B", 2, 1)
    p.number("Glow", 6.0)
    p.number("Rough", 0.8)
    return p.finish("""
float3 Base = pow(max(Shade, 0), 2.2);
float3 Tint = float3(R, G, B);
if (Kind < 0.75 && Kind > 0.125) { Base *= Tint; }
Emissive = Kind < 0.375 ? Base * Glow : 0;
Roughness = Rough;
return Kind < 0.375 ? Base * 0.2 : Base;
""", {"Emissive": (MP.MP_EMISSIVE_COLOR, FLOAT3), "Roughness": (MP.MP_ROUGHNESS, FLOAT1)})


def facade_material(shared):
    p = Paint("M_Facade")
    p.see_through(shared)
    p.uv("UV", 0)
    p.uv("Wall", 1)
    p.per_copy("ColumnsX", 0, 4)
    p.per_copy("ColumnsY", 1, 4)
    p.per_copy("Floors", 2, 4)
    p.per_copy("Seed", 3, 0)
    p.per_copy("R", 4, 0.5)
    p.per_copy("G", 5, 0.5)
    p.per_copy("B", 6, 0.5)
    p.number("WindowWidth", 0.5)
    p.number("WindowHeight", 0.55)
    p.number("Lit", 0.4)
    p.number("Glow", 2.0)
    p.number("Shops", 0.0)
    p.colour("Glass", 0.02, 0.035, 0.05)
    return p.finish(NOISE + """
Seed = round(Seed);
Wall = round(Wall);
float2 Count = round(float2(lerp(ColumnsX, ColumnsY, Wall.x), Floors));
float2 Cell = UV * Count;
float2 Id = floor(Cell), In = frac(Cell);
float2 Pixel = max(fwidth(UV) * Count, 1e-4);
float R1 = N.Hash(Id * 1.7 + Seed * 13.1 + Wall.y * 37.3);
float R2 = N.Hash(Id.yx * 2.3 + Seed * 7.7 + Wall.y * 11.9);
bool Shop = Shops > 0.5 && Id.y < 1;

float2 Half = float2(WindowWidth, WindowHeight) * 0.5;
float2 Centre = float2(0.5, 0.52);
if (Shop) { Half = float2(0.43, 0.30); Centre.y = 0.38; }
float Window = N.Cover(In.x - Centre.x, Half.x, Pixel.x) * N.Cover(In.y - Centre.y, Half.y, Pixel.y);
// Far away single windows blur into an even shade.
Window = lerp(Window, 4 * Half.x * Half.y, saturate(max(Pixel.x, Pixel.y) * 1.6 - 0.6));
float Bar = N.Cover(In.x - 0.5, 0.025, Pixel.x) * (Shop ? 0 : 0.8);
Window *= 1 - Bar;

float3 Paint = float3(R, G, B);
float Band = N.Cover(In.y, 0.05, Pixel.y) + N.Cover(In.y - 1, 0.05, Pixel.y);
Paint *= 1 + 0.22 * Band;
Paint *= lerp(0.62, 1.0, smoothstep(0, 1.3, Cell.y));      // dirt and shade near the street
Paint *= lerp(0.94, 1.06, N.Hash(Id + Seed));
if (Shop)
{
	// A coloured awning over the shop window.
	float Awning = N.Cover(In.y - 0.80, 0.10, Pixel.y);
	float3 Colours = 0.5 + 0.5 * cos(6.283 * (R2 + float3(0, 0.33, 0.67)));
	float Stripes = lerp(step(0.5, frac(In.x * 5)), 0.5, saturate(Pixel.x * 6));
	Paint = lerp(Paint, lerp(Colours * 0.55, 0.75, Stripes), Awning);
}

bool On = Shop ? R1 < 0.8 : R1 < Lit;
float3 Lamp = lerp(float3(1.0, 0.50, 0.17), float3(1.0, 0.78, 0.48), R2);
if (R2 > 0.93) { Lamp = float3(0.45, 0.72, 1.0); }          // a television
float Room = On ? lerp(0.45, 1.0, frac(R1 * 17.0)) * lerp(0.75, 1.1, In.y) : 0;
Emissive = Window * Room * Lamp * Glow;
Roughness = lerp(0.85, 0.16, Window);
Specular = lerp(0.35, 0.8, Window);
return lerp(Paint, Glass, Window);
""", {"Emissive": (MP.MP_EMISSIVE_COLOR, FLOAT3), "Roughness": (MP.MP_ROUGHNESS, FLOAT1), "Specular": (MP.MP_SPECULAR, FLOAT1)})


def road_material():
    p = Paint("M_Road")
    p.uv()
    p.place()
    p.time()
    p.per_copy("Length", 0, 1000)
    p.per_copy("Width", 1, 520)
    p.per_copy("Safe", 2, 0)
    p.number("Kind", 0.0)  # 0 street, 1 junction, 2 highway
    p.colour("SafeColour", 0.02, 0.75, 0.22)
    return p.finish(NOISE + """
float Pixel = max(max(length(ddx(World.xy)), length(ddy(World.xy))), 0.5);
float Patches = N.Smooth(World.xy / 260) * 0.6 + N.Smooth(World.xy / 70) * 0.4;
float Grain = lerp(N.Smooth(World.xy / 6), 0.5, saturate(Pixel / 8));
float3 Road = float3(0.030, 0.032, 0.038) * (0.75 + 0.5 * Patches) * (0.85 + 0.3 * Grain);
float Paint = 0;
float Edge = 0;
if (Kind < 0.5 || Kind > 1.5)
{
	float Along = UV.x * Length;
	float Across = (UV.y - 0.5) * Width;
	float End = min(Along, Length - Along);
	float Open = Kind > 1.5 ? 1 : smoothstep(520, 560, End);
	float Dash = N.Cover(abs(frac(Along / 300) - 0.5) * 300, 80, Pixel);
	if (Kind > 1.5)
	{
		Paint = N.Cover(abs(Across) - 22, 6, Pixel) * 1.0;                                  // double centre line
		Paint = max(Paint, N.Cover(abs(Across) - Width * 0.25, 7, Pixel) * Dash);
		Paint = max(Paint, N.Cover(abs(Across) - Width * 0.47, 8, Pixel));
	}
	else
	{
		Paint = N.Cover(Across, 8, Pixel) * Dash * Open;
		// Zebra crossings at both ends.
		if (Length > 1500)
		{
			float Zebra = N.Cover(abs(frac(Across / 74) - 0.5) * 74, 19, Pixel);
			Paint = max(Paint, Zebra * N.Cover(End - 430, 62, Pixel) * step(abs(Across), Width * 0.44));
		}
		Edge = N.Cover(abs(Across) - Width * 0.5, 13, Pixel);                               // kerb
	}
	Road *= 1 - 0.18 * N.Cover(abs(abs(Across) - Width * 0.25) - 42, 16, Pixel);            // tyre tracks
}
Road = lerp(Road, 0.42, Paint * (0.65 + 0.35 * Grain));
Road = lerp(Road, float3(0.30, 0.29, 0.27), Edge);
float Pulse = 0.85 + 0.15 * sin(Time * 2.2 + dot(World.xy, float2(0.0011, 0.0007)));
Emissive = SafeColour * Safe * Pulse * (0.13 + 1.1 * Edge + 0.5 * Paint);
Roughness = lerp(0.62, 0.9, Patches);
return lerp(Road, SafeColour * 0.3, Safe * 0.45);
""", {"Emissive": (MP.MP_EMISSIVE_COLOR, FLOAT3), "Roughness": (MP.MP_ROUGHNESS, FLOAT1)})


def paving_material():
    p = Paint("M_Paving")
    p.place()
    p.number("Tile", 120)
    p.colour("Stone", 0.22, 0.21, 0.195)
    return p.finish(NOISE + """
float Pixel = max(max(length(ddx(World.xy)), length(ddy(World.xy))), 0.5);
float2 Cell = World.xy / Tile;
float2 In = abs(frac(Cell) - 0.5) * Tile;
float Joint = max(N.Cover(In.x - Tile * 0.5, 4, Pixel), N.Cover(In.y - Tile * 0.5, 4, Pixel));
float Shade = lerp(0.86 + 0.28 * N.Hash(floor(Cell)), 1, saturate(Pixel / Tile));
Shade *= 0.82 + 0.36 * N.Smooth(World.xy / 420);
Roughness = 0.88;
return Stone * Shade * (1 - 0.35 * Joint);
""", {"Roughness": (MP.MP_ROUGHNESS, FLOAT1)})


def grass_material():
    p = Paint("M_Grass")
    p.place()
    return p.finish(NOISE + """
float Pixel = max(max(length(ddx(World.xy)), length(ddy(World.xy))), 0.5);
float Big = N.Smooth(World.xy / 5200) * 0.65 + N.Smooth(World.xy / 1700 + 9) * 0.35;
float Mid = N.Smooth(World.xy / 420) * 0.6 + N.Smooth(World.xy / 150) * 0.4;
float Fine = lerp(N.Smooth(World.xy / 22), 0.5, saturate(Pixel / 25));
float3 Green = lerp(float3(0.040, 0.085, 0.022), float3(0.105, 0.145, 0.040), Big);
Green = lerp(Green, float3(0.17, 0.15, 0.07), smoothstep(0.62, 0.85, Big) * 0.55);
Roughness = 0.95;
return Green * (0.72 + 0.4 * Mid) * (0.8 + 0.4 * Fine);
""", {"Roughness": (MP.MP_ROUGHNESS, FLOAT1)})


def overlay_material():
    """Routes, rings and markers. They stay faintly visible behind buildings."""
    p = Paint("M_Overlay", translucent=True, through=True)
    p.uv()
    p.time()
    p.per_copy("Length", 0, 1000)
    p.per_copy("Width", 1, 100)
    p.per_copy("Start", 2, 0)
    p.number("Kind", 0.0)  # 0 moving arrows, 1 ring, 2 filled circle, 3 dashed turning ring, 4 plain strip
    p.number("Strength", 1.0)
    p.number("Behind", 0.25)
    p.number("Bright", 2.0)
    p.colour("Colour", 0.1, 0.35, 1.0)
    p.use("Scene", p.node(unreal.MaterialExpressionSceneDepth))
    p.use("Depth", p.node(unreal.MaterialExpressionPixelDepth))
    return p.finish("""
float Alpha = 0;
if (Kind < 0.5)
{
	float Along = UV.x * Length + Start;
	float Across = abs(UV.y - 0.5) * 2;
	float Pixel = fwidth(Across);
	float Body = saturate((1 - Across) / max(Pixel * 1.5, 0.08));
	float Wave = frac((Along + Across * Width * 0.5) / (Width * 2.6) - Time * 1.1);
	float Arrow = smoothstep(0.0, 0.12, Wave) * (1 - smoothstep(0.42, 0.55, Wave));
	Alpha = Body * lerp(0.38, 1.0, Arrow);
}
else if (Kind > 3.5)
{
	float Across = abs(UV.y - 0.5) * 2;
	Alpha = saturate((1 - Across) / max(fwidth(Across) * 1.5, 0.08));
}
else
{
	float2 P = (UV - 0.5) * 2;
	float R = length(P);
	float Pixel = max(fwidth(R), 0.02);
	if (Kind < 1.5)
	{
		float Size = 0.86 + 0.06 * sin(Time * 3.5);
		Alpha = saturate((0.07 - abs(R - Size)) / Pixel + 0.5) + 0.20 * saturate((Size - 0.06 - R) / Pixel);
	}
	else if (Kind < 2.5)
	{
		Alpha = saturate((0.94 - R) / Pixel) * (0.55 + 0.45 * smoothstep(0.55, 0.9, R)) ;
	}
	else
	{
		float Turn = frac((atan2(P.y, P.x) / 6.2832 + Time * 0.06) * 10);
		Alpha = saturate((0.10 - abs(R - 0.86)) / Pixel + 0.5) * smoothstep(0, 0.08, Turn) * (1 - smoothstep(0.62, 0.7, Turn));
		Alpha += 0.30 * saturate((0.72 - R) / Pixel);
	}
}
// Hidden by low things such as cars, but still faintly there behind buildings.
float Below = Depth - Scene;
float Seen = Below < 12 ? 1 : Behind * smoothstep(320, 420, Below);
Opacity = saturate(Alpha) * Strength * Seen;
return Colour * Bright;
""", {"Opacity": (MP.MP_OPACITY, FLOAT1)}, first=MP.MP_EMISSIVE_COLOR)


def light_material():
    """Pools of lamp light on the ground, headlights, and the beams at the exits."""
    p = Paint("M_Light", translucent=True, additive=True, two_sided=True)
    p.uv()
    p.time()
    p.number("Kind", 0.0)  # 0 pool, 1 headlight, 2 tall beam
    p.number("Bright", 1.0)
    p.colour("Colour", 1.0, 0.55, 0.2)
    return p.finish("""
float Light = 0;
if (Kind < 0.5)
{
	float R = length(UV - 0.5) * 2;
	Light = pow(saturate(1 - R), 2);
}
else if (Kind < 1.5)
{
	float Across = abs(UV.y - 0.5) * 2 / lerp(0.45, 1.0, UV.x);
	Light = pow(saturate(1 - Across), 0.8) * pow(1 - UV.x, 1.4) * smoothstep(0, 0.06, UV.x);
}
else
{
	Light = pow(1 - UV.y, 2.2) * (0.85 + 0.15 * sin(Time * 2));
}
Opacity = saturate(Light);
return Colour * Bright * Light;
""", {"Opacity": (MP.MP_OPACITY, FLOAT1)}, first=MP.MP_EMISSIVE_COLOR)


def siren_material():
    p = Paint("M_Siren")
    p.uv()
    p.time()
    p.number("Phase", 0)
    return p.finish("""
bool Left = UV.y < 0.5;
float Flash = frac(Time * 1.7 + Phase + (Left ? 0 : 0.5));
float On = Flash < 0.5 ? step(0.35, frac(Flash * 6)) : 0.06;
float3 Colour = Left ? float3(1.0, 0.02, 0.02) : float3(0.03, 0.12, 1.0);
Emissive = Colour * On * 45;
return Colour * 0.3;
""", {"Emissive": (MP.MP_EMISSIVE_COLOR, FLOAT3)})


# ------------------------------------------------------------------ models

CONCRETE, DARK, METAL = (176, 172, 164), (44, 46, 50), (120, 124, 130)
WARM, GOLD = (255, 190, 110), (232, 176, 60)


def strip():
    m = Model()
    m.face([(-50, -50, 0), (50, -50, 0), (50, 50, 0), (-50, 50, 0)], out=(0, 0, 1), uvs=[(0, 0), (1, 0), (1, 1), (0, 1)])
    return m


def disc():
    import math
    m = Model()
    around = [(math.cos(2 * math.pi * i / 40), math.sin(2 * math.pi * i / 40)) for i in range(40)]
    for i in range(40):
        a, b = around[i], around[(i + 1) % 40]
        m.face([(0, 0, 0), (a[0] * 50, a[1] * 50, 0), (b[0] * 50, b[1] * 50, 0)], out=(0, 0, 1),
               uvs=[(0.5, 0.5), (a[0] / 2 + 0.5, a[1] / 2 + 0.5), (b[0] / 2 + 0.5, b[1] / 2 + 0.5)])
    return m


def beam():
    m = Model()
    m.tube((0, 0, 0), (0, 0, 100), 50, 50, (255, 255, 255), sides=24, cap=False)
    return m


def walls():
    """Four walls around a 1 m footprint, 1 m high. The game stretches them."""
    m = Model()
    corners = [(-50, -50), (50, -50), (50, 50), (-50, 50)]
    for i, out in enumerate(((0, -1, 0), (1, 0, 0), (0, 1, 0), (-1, 0, 0))):
        a, b = corners[i], corners[(i + 1) % 4]
        m.face([(*a, 0), (*b, 0), (*b, 100), (*a, 100)], out=out, uvs=[(0, 0), (1, 0), (1, 1), (0, 1)], uv1=(float(i % 2), float(i)))
    return m


def flat_roof():
    m = Model()
    m.box((0, 0, 4), (100, 100, 8), (205, 202, 196), TINT)
    for x, y, a, b in ((0, -50, 105, 6), (0, 50, 105, 6), (-50, 0, 6, 105), (50, 0, 6, 105)):
        m.box((x, y, 18), (a, b, 44), (225, 222, 216), PLAIN)
    return m


def gable_roof():
    """The ridge runs along X. 1 m footprint, 1 m high."""
    m = Model()
    e, w = 56, 54
    m.face([(-e, -w, -6), (e, -w, -6), (e, 0, 100), (-e, 0, 100)], (235, 235, 235), TINT, out=(0, -1, 1))
    m.face([(-e, w, -6), (e, w, -6), (e, 0, 100), (-e, 0, 100)], (205, 205, 205), TINT, out=(0, 1, 1))
    for x, out in ((-50, (-1, 0, 0)), (50, (1, 0, 0))):
        m.face([(x, -50, 0), (x, 50, 0), (x, 0, 92)], (214, 205, 190), out=out)
    for y in (-w, w):
        m.face([(-e, y, -6), (e, y, -6), (e, y, -16), (-e, y, -16)], (235, 232, 226), out=(0, y, 0))
    return m


def hip_roof():
    m = Model()
    e, r = 56, 22
    m.face([(-e, -e, -6), (e, -e, -6), (r, 0, 100), (-r, 0, 100)], (235, 235, 235), TINT, out=(0, -1, 1))
    m.face([(-e, e, -6), (e, e, -6), (r, 0, 100), (-r, 0, 100)], (205, 205, 205), TINT, out=(0, 1, 1))
    m.face([(-e, -e, -6), (-e, e, -6), (-r, 0, 100)], (220, 220, 220), TINT, out=(-1, 0, 1))
    m.face([(e, -e, -6), (e, e, -6), (r, 0, 100)], (190, 190, 190), TINT, out=(1, 0, 1))
    return m


def roof_unit():
    m = Model()
    m.box((0, 0, 35), (120, 90, 70), (168, 172, 176))
    m.tube((-28, 0, 70), (-28, 0, 76), 22, 22, DARK, sides=10)
    m.tube((28, 0, 70), (28, 0, 76), 22, 22, DARK, sides=10)
    m.box((85, 0, 18), (50, 40, 36), (140, 144, 150))
    return m


def water_tank():
    m = Model()
    for x in (-36, 36):
        for y in (-36, 36):
            m.box((x, y, 45), (8, 8, 90), DARK)
    m.tube((0, 0, 90), (0, 0, 210), 58, 58, (134, 92, 60), sides=12)
    m.tube((0, 0, 210), (0, 0, 255), 64, 0, (92, 62, 44), sides=12)
    return m


def antenna():
    m = Model()
    m.box((0, 0, 20), (40, 40, 40), METAL)
    m.tube((0, 0, 40), (0, 0, 420), 7, 3, METAL, sides=5, cap=False)
    for z in (180, 260, 330):
        m.box((0, 0, z), (70, 5, 5), METAL)
    m.blob((0, 0, 425), (13, 13, 13), (255, 40, 30), GLOW, detail=0, rough=0)
    return m


def chimney():
    m = Model()
    m.box((0, 0, 60), (46, 46, 120), (150, 82, 62))
    m.box((0, 0, 124), (56, 56, 12), CONCRETE)
    return m


def billboard():
    m = Model()
    for y in (-130, 130):
        m.box((0, y, 70), (12, 12, 140), DARK)
    m.box((0, 0, 230), (16, 400, 180), DARK)
    for x in (-9, 9):
        m.face([(x, -188, 152), (x, 188, 152), (x, 188, 308), (x, -188, 308)], (255, 255, 255), NEON, out=(x, 0, 0))
        m.box((x * 1.06, 0, 252), (2, 300, 30), (40, 44, 60))
        m.box((x * 1.06, -x * 4, 200), (2, 220, 22), (40, 44, 60))
    return m


def round_tree(seed):
    m = Model()
    rng = random.Random(seed)
    m.tube((0, 0, 0), (0, 0, 170), 17, 10, (98, 70, 48), sides=6, cap=False)
    m.blob((0, 0, 270), (135, 135, 125), (138, 172, 80), TINT, seed=seed)
    for i in range(3):
        m.blob((rng.uniform(-75, 75), rng.uniform(-75, 75), 240 + i * 55), (88, 88, 78), (150, 184, 84), TINT, seed=seed + i + 1)
    return m


def pine_tree(seed):
    m = Model()
    rng = random.Random(seed)
    m.tube((0, 0, 0), (0, 0, 110), 14, 11, (88, 62, 44), sides=6, cap=False)
    for i in range(4):
        low, size = 70 + i * 95, 130 - i * 27
        lean = (rng.uniform(-6, 6), rng.uniform(-6, 6))
        m.tube((lean[0], lean[1], low), (0, 0, low + 170), size, 0, (86 + i * 9, 132 + i * 10, 84 + i * 6), TINT, sides=9, smooth=False)
    return m


def bush():
    m = Model()
    m.blob((0, 0, 38), (62, 56, 46), (104, 138, 60), TINT, seed=5)
    m.blob((48, 22, 28), (44, 44, 34), (116, 148, 66), TINT, seed=6, detail=0)
    return m


def lamp():
    m = Model()
    m.tube((0, 0, 0), (0, 0, 30), 13, 10, DARK, sides=6)
    m.tube((0, 0, 30), (0, 0, 400), 6, 4.5, DARK, sides=6, cap=False)
    m.tube((0, 0, 398), (95, 0, 425), 4.5, 4, DARK, sides=5)
    m.box((105, 0, 424), (64, 24, 10), DARK, bottom=False)
    m.box((105, 0, 415), (54, 20, 8), WARM, GLOW, bottom=True)
    return m


def wheels(m, length, width, radius):
    for x in (-length, length):
        for side in (-1, 1):
            m.tube((x, side * (width - 22), radius), (x, side * width, radius), radius, radius, (24, 24, 26), sides=10)
            m.tube((x, side * width, radius), (x, side * (width + 1.5), radius), radius * 0.55, radius * 0.5, (150, 152, 156), sides=8)


def lights(m, front, back, width, z):
    for side in (-1, 1):
        m.box((front, side * width, z), (6, 34, 14), (240, 236, 220))
        m.box((back, side * width, z + 4), (6, 34, 14), (150, 14, 14))


def sedan():
    m = Model()
    white, glass = (236, 236, 236), (30, 38, 46)
    m.box((0, 0, 50), (420, 178, 46), white, TINT, top=(0.985, 0.95), bottom=True)
    m.box((4, 0, 80), (414, 169, 16), white, TINT, top=(0.94, 0.92))
    side = (glass, PLAIN)
    m.box((-18, 0, 109), (245, 156, 44), glass, top=(0.66, 0.84), shift=(-10, 0), colours={"top": (white, TINT), "left": side, "right": side})
    wheels(m, 132, 92, 33)
    lights(m, 209, -209, 62, 60)
    return m


def van():
    m = Model()
    white, glass = (240, 240, 240), (30, 38, 46)
    m.box((-25, 0, 112), (410, 188, 160), white, TINT, top=(0.98, 0.92), bottom=True)
    m.box((205, 0, 78), (62, 184, 92), white, TINT, top=(0.7, 0.94), shift=(-9, 0))
    m.box((180, 0, 148), (46, 160, 56), glass, top=(0.4, 0.94), shift=(-14, 0))
    wheels(m, 138, 96, 36)
    lights(m, 237, -230, 64, 70)
    return m


def barrier():
    m = Model()
    for y in (-105, 105):
        m.box((0, y, 12), (74, 12, 12), DARK)
        m.box((0, y, 55), (12, 12, 90), DARK)
        m.blob((0, y, 112), (13, 13, 13), (255, 120, 20), GLOW, detail=0, rough=0)
    for z in (46, 84):
        for i in range(8):
            m.box((0, -122.5 + i * 35, z), (11, 35, 26), (255, 60, 45) if i % 2 else (255, 250, 244), GLOW if i % 2 else PLAIN, bottom=True)
    return m


def gantry():
    """The sign over the highway at each exit. Cars leave along +X."""
    m = Model()
    for y in (-420, 420):
        m.box((0, y, 310), (36, 36, 620), METAL)
        m.box((0, y, 14), (80, 80, 28), CONCRETE)
    m.box((0, 0, 560), (26, 860, 26), METAL)
    m.box((0, 0, 640), (26, 860, 26), METAL)
    for i in range(8):
        m.box((0, -367 + i * 105, 600), (14, 14, 70), METAL)
    for side in (-1, 1):
        x = side * 22
        m.box((x * 0.8, 0, 590), (12, 620, 210), (10, 62, 38), GLOW, bottom=True)
        for y, z, a, b in ((0, 688, 600, 8), (0, 492, 600, 8), (-298, 590, 8, 200), (298, 590, 8, 200)):
            m.box((x * 1.12, y, z), (4, a, b), (240, 244, 240), GLOW, bottom=True)
    return m


def bank():
    """A small bank with columns. The front faces +X."""
    m = Model()
    stone, pale = (206, 196, 176), (228, 220, 202)
    for i in range(3):
        m.box((30 - i * 14, 0, 10 + i * 20), (780 - i * 44, 900 - i * 44, 20), pale)
    m.box((-60, 0, 235), (540, 760, 350), stone)
    for i in range(6):
        m.tube((285, -330 + i * 132, 60), (285, -330 + i * 132, 400), 27, 23, pale, sides=12)
        m.box((285, -330 + i * 132, 70), (66, 66, 20), pale)
        m.box((285, -330 + i * 132, 394), (64, 64, 16), pale)
    for i in range(5):
        m.box((213, -264 + i * 132, 230 if i != 2 else 190), (8, 66, 210 if i != 2 else 250), WARM, GLOW)
    m.box((0, 0, 425), (700, 830, 50), pale, bottom=True)
    for x, out in ((350, 1), (-350, -1)):
        m.face([(x, -415, 450), (x, 415, 450), (x, 0, 590)], stone, out=(out, 0, 0))
    m.face([(-350, -415, 450), (350, -415, 450), (350, 0, 590), (-350, 0, 590)], (112, 148, 132), out=(0, -1, 1))
    m.face([(-350, 415, 450), (350, 415, 450), (350, 0, 590), (-350, 0, 590)], (100, 134, 120), out=(0, 1, 1))
    # A gold coin standing on the roof, so the bank is easy to find.
    m.box((0, 0, 600), (70, 70, 50), pale)
    m.tube((-16, 0, 730), (16, 0, 730), 118, 118, GOLD, GLOW, sides=24)
    m.tube((16, 0, 730), (-16, 0, 730), 118, 118, GOLD, GLOW, sides=24)
    for x in (-19, 19):
        m.box((x, 0, 730), (5, 16, 150), (110, 70, 10), bottom=True)
        for y, z in ((0, 775), (0, 730), (0, 685)):
            m.box((x, y, z), (6, 84, 15), (110, 70, 10), bottom=True)
        m.box((x, -35 if x > 0 else 35, 752), (6, 15, 50), (110, 70, 10), bottom=True)
        m.box((x, 35 if x > 0 else -35, 708), (6, 15, 50), (110, 70, 10), bottom=True)
    return m


def light_bar():
    m = Model()
    m.box((0, 0, 5), (34, 118, 10), DARK)
    m.face([(-13, -54, 10.5), (13, -54, 10.5), (13, 54, 10.5), (-13, 54, 10.5)], out=(0, 0, 1), slot=1, uvs=[(0, 0), (1, 0), (1, 1), (0, 1)])
    corners = [(-13, -54), (13, -54), (13, 54), (-13, 54)]
    uv = [0, 0, 1, 1]
    for i, out in enumerate(((0, -1, 0), (1, 0, 0), (0, 1, 0), (-1, 0, 0))):
        j = (i + 1) % 4
        a, b = corners[i], corners[j]
        m.face([(*a, 10), (*b, 10), (*b, 27), (*a, 27)], out=out, slot=1, uvs=[(0, uv[i]), (0, uv[j]), (0, uv[j]), (0, uv[i])])
    m.face([(*c, 27) for c in corners], out=(0, 0, 1), slot=1, uvs=[(0, v) for v in uv])
    return m


def main():
    shared = shared_numbers()
    model = model_material(shared)
    facade = facade_material(shared)
    road = road_material()
    paving = paving_material()
    grass = grass_material()
    overlay = overlay_material()
    light = light_material()
    siren = siren_material()

    variant("MI_FacadeGlass", facade, {"WindowWidth": 0.88, "WindowHeight": 0.74, "Lit": 0.34, "Glow": 1.5}, {"Glass": (0.035, 0.075, 0.105)})
    variant("MI_FacadeFlats", facade, {"WindowWidth": 0.46, "WindowHeight": 0.56, "Lit": 0.42, "Shops": 1})
    variant("MI_FacadeHouse", facade, {"WindowWidth": 0.36, "WindowHeight": 0.46, "Lit": 0.5})
    variant("MI_Junction", road, {"Kind": 1})
    variant("MI_Highway", road, {"Kind": 2})
    variant("MI_Yard", paving, {"Tile": 260}, {"Stone": (0.12, 0.115, 0.105)})

    blue, pale, red, white, orange = (0.04, 0.24, 1.0), (0.12, 0.30, 0.85), (1.0, 0.03, 0.02), (0.85, 0.92, 1.0), (1.0, 0.36, 0.02)
    variant("MI_BlockRoute", overlay, {"Kind": 0, "Bright": 3.2}, {"Colour": blue})
    variant("MI_ChaseRoute", overlay, {"Kind": 0, "Bright": 1.6, "Strength": 0.55}, {"Colour": pale})
    variant("MI_PlannedBlock", overlay, {"Kind": 3, "Bright": 1.5, "Behind": 0.4}, {"Colour": red})
    variant("MI_Move", overlay, {"Kind": 1, "Bright": 1.7, "Behind": 0.5}, {"Colour": white})
    variant("MI_MoveHovered", overlay, {"Kind": 2, "Bright": 3.5, "Behind": 0.6}, {"Colour": orange})
    variant("MI_RobberRing", overlay, {"Kind": 1, "Bright": 2.0, "Behind": 0.6}, {"Colour": (1.0, 0.01, 0.22)})
    variant("MI_CopRing", overlay, {"Kind": 1, "Bright": 2.4, "Behind": 0.5, "Strength": 0.8}, {"Colour": blue})
    variant("MI_ExitRing", overlay, {"Kind": 1, "Bright": 2.6, "Behind": 0.5}, {"Colour": (1.0, 0.55, 0.05)})
    variant("MI_BankRing", overlay, {"Kind": 1, "Bright": 1.6, "Behind": 0.4, "Strength": 0.8}, {"Colour": (1.0, 0.62, 0.1)})
    # For showing how the police think.
    pink, green = (1.0, 0.04, 0.22), (0.03, 0.85, 0.22)
    variant("MI_RobberArea", overlay, {"Kind": 4, "Bright": 1.3, "Behind": 0.5, "Strength": 0.8}, {"Colour": pink})
    variant("MI_CopArea", overlay, {"Kind": 4, "Bright": 1.6, "Behind": 0.5, "Strength": 0.8}, {"Colour": blue})
    variant("MI_RobberDot", overlay, {"Kind": 2, "Bright": 1.6, "Behind": 0.6}, {"Colour": pink})
    variant("MI_CopDot", overlay, {"Kind": 2, "Bright": 2.0, "Behind": 0.6}, {"Colour": blue})
    variant("MI_Pair", overlay, {"Kind": 4, "Bright": 1.2, "Behind": 0.7, "Strength": 0.8}, {"Colour": white})
    variant("MI_Flow", overlay, {"Kind": 0, "Bright": 2.2, "Behind": 0.6}, {"Colour": green})
    variant("MI_FlowDot", overlay, {"Kind": 2, "Bright": 1.8, "Behind": 0.6}, {"Colour": green})
    variant("MI_NewRoute", overlay, {"Kind": 4, "Bright": 1.7, "Behind": 0.8}, {"Colour": orange})
    variant("MI_LampPool", light, {"Kind": 0, "Bright": 0.55}, {"Colour": (1.0, 0.52, 0.18)})
    variant("MI_Headlight", light, {"Kind": 1, "Bright": 0.7}, {"Colour": (1.0, 0.86, 0.62)})
    variant("MI_ExitBeam", light, {"Kind": 2, "Bright": 1.5}, {"Colour": (1.0, 0.62, 0.08)})

    models = {
        "SM_Strip": (strip(), [road]), "SM_Disc": (disc(), [road]), "SM_Beam": (beam(), [light]),
        "SM_Walls": (walls(), [facade]), "SM_FlatRoof": (flat_roof(), [model]), "SM_GableRoof": (gable_roof(), [model]), "SM_HipRoof": (hip_roof(), [model]),
        "SM_RoofUnit": (roof_unit(), [model]), "SM_WaterTank": (water_tank(), [model]), "SM_Antenna": (antenna(), [model]),
        "SM_Chimney": (chimney(), [model]), "SM_Billboard": (billboard(), [model]),
        "SM_TreeRound": (round_tree(3), [model]), "SM_TreeWide": (round_tree(11), [model]), "SM_TreePine": (pine_tree(7), [model]), "SM_Bush": (bush(), [model]),
        "SM_Lamp": (lamp(), [model]), "SM_Sedan": (sedan(), [model]), "SM_Van": (van(), [model]),
        "SM_Barrier": (barrier(), [model]), "SM_Gantry": (gantry(), [model]), "SM_Bank": (bank(), [model]), "SM_LightBar": (light_bar(), [model, siren]),
    }
    for name, (shape, materials) in models.items():
        unreal.log_warning("Created %s with %d triangles" % (name, shape.save(FOLDER + name, materials)))


main()
