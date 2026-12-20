/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/selection_box.h"

#include "_convert.h"
#include "_rules.h"
#include "_surface.h"
#include "ccini.h"
#include "color.hh"
#include "convert.h"
#include "draw.h"
#include "dsurface.h"
#include "face.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "_voxel.h"
#include "globals.h"
#include "motlib.h"
#include "voxel.h"
#include "voxlib.h"
#include "infantry.h"
#include "infatype.h"
#include "objtype.h"
#include "rules.h"
#include "savestream.h"
#include "shapeset.h"
#include "surface.h"
#include "techno.h"
#include "techtype.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <unordered_map>


enum SelectionClassType
{
	SELECTION_CLASS_NONE,
	SELECTION_CLASS_HARVESTER,
	SELECTION_CLASS_SUPPORT,
	SELECTION_CLASS_AIR,
	SELECTION_CLASS_HERO,
	SELECTION_CLASS_MISSION,
	SELECTION_CLASS_DETECTOR,
	SELECTION_CLASS_ENGINEER,
	SELECTION_CLASS_SPY,
	SELECTION_CLASS_STEALTH,
	SELECTION_CLASS_COUNT
};


static char const * const SelectionClassNames[SELECTION_CLASS_COUNT] = {
	"Normal", "Harvester", "Support", "Air", "Hero", "Mission", "Detector", "Engineer", "Spy", "Stealth"
};


static std::array<RGBClass, SELECTION_CLASS_COUNT> const DefaultClassColors = {
	RGBClass(255, 255, 255), RGBClass(60, 230, 90), RGBClass(235, 40, 50), RGBClass(255, 255, 255),
	RGBClass(255, 255, 255), RGBClass(255, 255, 255), RGBClass(90, 200, 255), RGBClass(255, 150, 30),
	RGBClass(255, 255, 255), RGBClass(170, 110, 255)
};


static std::array<RGBClass, SELECTION_CLASS_COUNT> ClassColors = DefaultClassColors;


enum RoleIconType
{
	ROLE_ICON_NONE,
	ROLE_ICON_MEDIC,
	ROLE_ICON_REPAIR,
	ROLE_ICON_TIBERIUM,
	ROLE_ICON_HUMAN,
	ROLE_ICON_RADAR,
	ROLE_ICON_FLAG,
	ROLE_ICON_MASK,
	ROLE_ICON_STEALTH,
	ROLE_ICON_VEINS,
	ROLE_ICON_COUNT
};


static char const * const RoleIconNames[ROLE_ICON_COUNT] = {
	"None", "Medic", "Repair", "Tiberium", "Human", "Radar", "Flag", "Mask", "Stealth", "Veins"
};


// Icon pictures, one string per row: '#' outline, 'a' class colour, 'b' darker class colour, 'c' white,
// 'd' and 'e' vein orange whatever the class colour.
static char const * const RoleIconRows[ROLE_ICON_COUNT][9] = {
	{ nullptr },
	{ "..####..", "..#aa#..", "###aa###", "#aaaaaa#", "#bbbbbb#", "###bb###", "..#bb#..", "..####..", nullptr },
	{ "###.###", "#a#.#a#", "#a###a#", "#aaaab#", "##aab##", ".#aab#.", ".#aab#.", ".#####.", nullptr },
	{ "....#....", ".#.#a#.#.", "#a##a##a#", "#ab#ab#b#", "#aabaabb#", ".#abbbb#.", "..#####..", nullptr },
	{ "..###..", ".#aa##.", ".#ab##.", "..###..", ".#aab#.", "#aaabb#", "#aaabb#", ".#####.", nullptr },
	{ ".#####.", "#bbbbb#", "#bbbcc#", "#bbcbb#", "#bbbbb#", "#bbbbb#", ".#####.", nullptr },
	{ "##.....", "#a####.", "#aaaaa#", "#aaaa#.", "#a###..", "#a#....", "#a#....", "###....", nullptr },
	{ ".#######.", "#ccccccc#", "#c##c##c#", "#ccc#ccc#", ".###.###.", nullptr },
	{ ".#####.", "#aabbb#", "#aabbb#", "#aabbb#", "#aabbb#", ".#####.", nullptr },
	{ ".##...##.", "#dd#.#dd#", "#d##.##d#", ".#d#.#d#.", "..#d#d#..", ".#ddddd#.", "#deeeeed#", ".#######.", nullptr },
};


static bool IsDisguiseBlink = false;


struct SelectionClassTypeData
{
	// -1 leaves the class to the type's own flags.
	int Class = -1;
	// -1 leaves the icon to the object's class.
	int Icon = -1;
};


struct SelectionBoxTypeData
{
	int Cells = 1;
	bool IsFrame = false;
	Point2D FrameSize = Point2D(0, 0);
	Point2D FrameOffset = Point2D(0, 0);
};


static SideTable<SelectionBoxTypeData> & Types(void)
{
	static SideTable<SelectionBoxTypeData> * table = new SideTable<SelectionBoxTypeData>;
	return(*table);
}


static SideTable<SelectionClassTypeData> & Classes(void)
{
	static SideTable<SelectionClassTypeData> * table = new SideTable<SelectionClassTypeData>;
	return(*table);
}


/// <summary>
static void Read_Role_Icon(TechnoTypeClass const * type, CCINIClass const & ini);


/// Reads Ext.SelectionClass= for a unit, infantry or aircraft type. An unknown name selects no class.
/// A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Selection_Box_Read_Class(TechnoTypeClass const * type, CCINIClass const & ini)
{
	Read_Role_Icon(type, ini);
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("SelectionClass"))) {
		return;
	}
	char text[32] = "";
	ini.Get_String(name, FORK_INI_KEY("SelectionClass"), "", text, sizeof(text));
	int found = SELECTION_CLASS_NONE;
	for (int index = 0; index < SELECTION_CLASS_COUNT; index++) {
		if (stricmp(text, SelectionClassNames[index]) == 0) {
			found = index;
		}
	}
	// A unit a player can own only one of is a hero, so the name Epic selects the same class.
	if (stricmp(text, "Epic") == 0) {
		found = SELECTION_CLASS_HERO;
	}
	Classes().Fetch(type).Class = found;
}


/// <summary>
/// Reads Ext.RoleIcon= for a unit, infantry or aircraft type: None, Medic, Repair, Tiberium, Human, Radar,
/// Flag, Mask or Stealth. A key the INI omits keeps the icon an earlier INI gave the type.
/// </summary>
static void Read_Role_Icon(TechnoTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("RoleIcon"))) {
		return;
	}
	char text[32] = "";
	ini.Get_String(name, FORK_INI_KEY("RoleIcon"), "", text, sizeof(text));
	int found = ROLE_ICON_NONE;
	for (int index = 0; index < ROLE_ICON_COUNT; index++) {
		if (stricmp(text, RoleIconNames[index]) == 0) {
			found = index;
		}
	}
	Classes().Fetch(type).Icon = found;
}


/// <summary>
/// Reads Ext.SelectionColor<Class>=R,G,B from [General]. Reading the rules file starts from the
/// default colours, so a scenario's colours do not carry over to the next scenario.
/// </summary>
void Selection_Box_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		ClassColors = DefaultClassColors;
	}
	if (&ini == RuleINI) {
		IsDisguiseBlink = false;
	}
	IsDisguiseBlink = ini.Get_Bool("General", FORK_INI_KEY("DisguiseBlink"), IsDisguiseBlink);
	for (int index = SELECTION_CLASS_HARVESTER; index < SELECTION_CLASS_COUNT; index++) {
		char key[64];
		std::snprintf(key, sizeof(key), FORK_INI_KEY("SelectionColor%s"), SelectionClassNames[index]);
		if (ini.Is_Present("General", key)) {
			TPoint3D<int> const rgb = ini.Get_Point("General", key, TPoint3D<int>(255, 255, 255));
			ClassColors[index] = RGBClass((unsigned char)std::clamp(rgb.X, 0, 255), (unsigned char)std::clamp(rgb.Y, 0, 255), (unsigned char)std::clamp(rgb.Z, 0, 255));
		}
	}
}


static int Class_Of(TechnoClass const * techno)
{
	TechnoTypeClass const * type = techno->Techno_Type_Class();
	SelectionClassTypeData const * data = Classes().Find(type);
	if (data != nullptr && data->Class >= 0) {
		return(data->Class);
	}
	if (techno->RTTI == RTTI_UNIT) {
		UnitTypeClass const * unit = ((UnitClass const *)techno)->Class;
		if (unit->IsToHarvest || unit->IsToVeinHarvest) {
			return(SELECTION_CLASS_HARVESTER);
		}
	}
	if (techno->RTTI == RTTI_INFANTRY) {
		InfantryTypeClass const * infantry = ((InfantryClass const *)techno)->Class;
		if (infantry->IsEngineer) {
			return(SELECTION_CLASS_ENGINEER);
		}
		if (infantry->IsDisguised) {
			return(SELECTION_CLASS_SPY);
		}
	}
	// A weapon that averages negative damage heals infantry or repairs vehicles.
	if ((techno->RTTI == RTTI_INFANTRY || techno->RTTI == RTTI_UNIT) && techno->Combat_Damage() < 0) {
		return(SELECTION_CLASS_SUPPORT);
	}
	return(SELECTION_CLASS_NONE);
}


// A hero gets a second line two pixels outside the first.
static int Thickness_Of(int selection_class)
{
	return(selection_class == SELECTION_CLASS_HERO ? 3 : 1);
}


/// <summary>
/// Returns the surface colour for the object's selection brackets: its class colour, or the given
/// colour for an object without a class.
/// </summary>
int Selection_Box_Bracket_Color(TechnoClass const * techno, int color)
{
	int const selection_class = Class_Of(techno);
	if (selection_class == SELECTION_CLASS_NONE) {
		return(color);
	}
	return(DSurface::Build_Hicolor_Pixel(ClassColors[selection_class]));
}


static void Draw_Corners(int left, int top, int right, int bottom, int arm, int color, int thickness, Rect const & cliprect)
{
	for (int step = 0; step < thickness; step += 2) {
		int const l = left - step;
		int const t = top - step;
		int const r = right + step;
		int const b = bottom + step;
		int const a = arm + step;
		LogicalSurface->Draw_Line(cliprect, Point2D(l, t), Point2D(l + a, t), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(l, t), Point2D(l, t + a), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(r, t), Point2D(r - a, t), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(r, t), Point2D(r, t + a), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(l, b), Point2D(l + a, b), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(l, b), Point2D(l, b - a), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(r, b), Point2D(r - a, b), color);
		LogicalSurface->Draw_Line(cliprect, Point2D(r, b), Point2D(r, b - a), color);
	}
}


static int Icon_Of(TechnoClass const * techno, int selection_class)
{
	SelectionClassTypeData const * data = Classes().Find(techno->Techno_Type_Class());
	if (data != nullptr && data->Icon >= 0) {
		return(data->Icon);
	}
	switch (selection_class) {
		case SELECTION_CLASS_SUPPORT: return(techno->RTTI == RTTI_INFANTRY ? ROLE_ICON_MEDIC : ROLE_ICON_REPAIR);
		case SELECTION_CLASS_HARVESTER:
			if (techno->RTTI == RTTI_UNIT && ((UnitClass const *)techno)->Class->IsToVeinHarvest) {
				return(ROLE_ICON_VEINS);
			}
			return(ROLE_ICON_TIBERIUM);
		case SELECTION_CLASS_DETECTOR: return(ROLE_ICON_RADAR);
		case SELECTION_CLASS_ENGINEER: return(ROLE_ICON_FLAG);
		case SELECTION_CLASS_SPY: return(ROLE_ICON_MASK);
		case SELECTION_CLASS_STEALTH: return(ROLE_ICON_STEALTH);
		default: return(ROLE_ICON_NONE);
	}
}


/// <summary>
/// Returns whether the object shows a role icon beside its health bar. The engine's own medic cross is
/// not drawn for such an object.
/// </summary>
bool Selection_Box_Has_Role_Icon(TechnoClass const * techno)
{
	return(Icon_Of(techno, Class_Of(techno)) != ROLE_ICON_NONE);
}


// Draws the object's role icon with its left edge at x, centred on y. Each row is drawn as runs of one colour.
static void Draw_Role_Icon(TechnoClass const * techno, int x, int y, Rect const & cliprect)
{
	int const selection_class = Class_Of(techno);
	int const icon = Icon_Of(techno, selection_class);
	if (icon == ROLE_ICON_NONE) {
		return;
	}
	RGBClass const base = ClassColors[selection_class];
	int const colors[6] = {
		DSurface::Build_Hicolor_Pixel(RGBClass(16, 16, 16)),
		DSurface::Build_Hicolor_Pixel(base),
		DSurface::Build_Hicolor_Pixel(RGBClass((unsigned char)(base.Get_Red() * 3 / 5), (unsigned char)(base.Get_Green() * 3 / 5), (unsigned char)(base.Get_Blue() * 3 / 5))),
		DSurface::Build_Hicolor_Pixel(RGBClass(235, 235, 235)),
		DSurface::Build_Hicolor_Pixel(RGBClass(255, 140, 30)),
		DSurface::Build_Hicolor_Pixel(RGBClass(170, 80, 10)),
	};
	char const * const * rows = RoleIconRows[icon];
	int height = 0;
	while (rows[height] != nullptr) {
		height++;
	}
	int const top = y - height / 2;
	for (int row = 0; row < height; row++) {
		char const * text = rows[row];
		for (int col = 0; text[col] != '\0';) {
			char const c = text[col];
			int end = col;
			while (text[end] == c) {
				end++;
			}
			int const index = c == '#' ? 0 : c == 'a' ? 1 : c == 'b' ? 2 : c == 'c' ? 3 : c == 'd' ? 4 : c == 'e' ? 5 : -1;
			if (index >= 0) {
				LogicalSurface->Draw_Line(cliprect, Point2D(x + col, top + row), Point2D(x + end - 1, top + row), colors[index]);
			}
			col = end;
		}
	}
}


/// <summary>
/// Draws the object's role icon just past the right end of a health bar that ends at bar_right on row bar_y.
/// </summary>
void Selection_Box_Draw_Role_Icon(TechnoClass const * techno, int bar_right, int bar_y, Rect const & cliprect)
{
	Draw_Role_Icon(techno, bar_right + 3, bar_y, cliprect);
}


/// <summary>
/// Returns whether a disguised infantry should be drawn as its disguise to its own player: with
/// Ext.DisguiseBlink=yes in [General] the disguise and the real look take turns every half second.
/// </summary>
bool Selection_Box_Show_Disguise_To_Owner(void)
{
	return(IsDisguiseBlink && (Frame / 8) % 2 == 0);
}


/// <summary>
/// Draws the normal select box of an object with a selection class as corner lines in its class colour,
/// over the area the select box shape covers. Returns false, and draws nothing, for an object without a
/// class or with a limpet mine attached, so the caller draws the shape.
/// </summary>
bool Selection_Box_Draw_Select_Shape(TechnoClass const * techno, int shape, Point2D const & point, Rect const & cliprect)
{
	int const selection_class = Class_Of(techno);
	ShapeSet const * shapes = (ShapeSet const *)ObjectTypeClass::SelectShapes;
	if (selection_class == SELECTION_CLASS_NONE || techno->LimpetType.Any() || shapes == nullptr) {
		return(false);
	}
	Rect const rect = shapes->Get_Rect(shape);
	if (!rect.Is_Valid()) {
		return(false);
	}
	int const left = point.X + rect.X - shapes->Get_Width() / 2;
	int const top = point.Y + rect.Y - shapes->Get_Height() / 2;
	int const arm = std::max(3, std::min(rect.Width, rect.Height) / 5);
	Draw_Corners(left, top, left + rect.Width - 1, top + rect.Height - 1, arm,
		DSurface::Build_Hicolor_Pixel(ClassColors[selection_class]), Thickness_Of(selection_class), cliprect);
	return(true);
}


/// <summary>
/// Reads Ext.SelectionCells= for a vehicle type, clamped to 1 to 8. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Selection_Box_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (ini.Is_Present(name, FORK_INI_KEY("SelectionCells"))) {
		Types().Fetch(type).Cells = std::clamp(ini.Get_Int(name, FORK_INI_KEY("SelectionCells"), 1), 1, 8);
	}
	if (ini.Is_Present(name, FORK_INI_KEY("SelectionStyle"))) {
		char style[32] = "";
		ini.Get_String(name, FORK_INI_KEY("SelectionStyle"), "", style, sizeof(style));
		Types().Fetch(type).IsFrame = stricmp(style, "Frame") == 0;
	}
	if (ini.Is_Present(name, FORK_INI_KEY("SelectionFrameSize"))) {
		Point2D const size = ini.Get_Point(name, FORK_INI_KEY("SelectionFrameSize"), Point2D(0, 0));
		Types().Fetch(type).FrameSize = Point2D(std::clamp(size.X, 0, 1024), std::clamp(size.Y, 0, 1024));
	}
	if (ini.Is_Present(name, FORK_INI_KEY("SelectionFrameOffset"))) {
		Point2D const offset = ini.Get_Point(name, FORK_INI_KEY("SelectionFrameOffset"), Point2D(0, 0));
		Types().Fetch(type).FrameOffset = Point2D(std::clamp(offset.X, -512, 512), std::clamp(offset.Y, -512, 512));
	}
}


/// <summary>
/// Returns the lepton dimensions the selection brackets and pip bar use. A core defender vehicle with
/// Ext.SelectionCells= gets its footprint widened to that many cells; every other object gets its type's dimensions.
/// </summary>
Point3D Selection_Box_Dimensions(TechnoClass const * techno)
{
	Point3D dim = techno->Techno_Type_Class()->Lepton_Dimensions();
	UnitClass const * unit = techno->RTTI == RTTI_UNIT ? (UnitClass const *)techno : nullptr;
	if (unit == nullptr || !unit->Class->IsCoreDefender) {
		return(dim);
	}
	SelectionBoxTypeData const * data = Types().Find(unit->Class);
	if (data != nullptr && data->Cells > 1) {
		dim.X *= data->Cells;
		dim.Y *= data->Cells;
	}
	return(dim);
}


// Returns the screen rectangle, relative to the draw point, that the bounding boxes of a voxel vehicle's
// sections cover at any of 32 facings on flat ground, or RECT_NONE when the vehicle has no voxel model.
static Rect Voxel_Rect(UnitTypeClass const * type)
{
	VoxelDataStruct const & voxel = type->Voxel;
	if (voxel.VoxLib == NULL || voxel.VoxLib->Load_Failed()) {
		return(RECT_NONE);
	}
	float min_x = 10000.0f;
	float min_y = 10000.0f;
	float max_x = -10000.0f;
	float max_y = -10000.0f;
	for (int facing = 0; facing < 32; facing++) {
		Matrix3D turn(true);
		turn.Rotate_Z((float)facing * 6.2831853f / 32.0f);
		Matrix3D const view = Get_Isometric_View_Matrix() * turn;
		for (unsigned layer = 0; layer < voxel.VoxLib->Get_Layer_Count(); layer++) {
			Matrix3D transform = view;
			if (voxel.MotLib != NULL && (int)layer < voxel.MotLib->Get_Layer_Count()) {
				transform = view * voxel.MotLib->Get_Layer_Matrix(layer, 0);
			}
			transform = VoxelCameraMatrix * transform;
			VoxelLibrary::LayerInfoStruct const & info = voxel.VoxLib->Get_Layer_Info(layer, 0);
			for (Vector3 const & corner : info.BoxCorner) {
				Vector3 const screen = transform * corner;
				min_x = std::min(min_x, screen.X);
				max_x = std::max(max_x, screen.X);
				min_y = std::min(min_y, -screen.Y);
				max_y = std::max(max_y, -screen.Y);
			}
		}
	}
	if (max_x < min_x || max_y < min_y) {
		return(RECT_NONE);
	}
	return(Rect((int)min_x, (int)min_y, (int)(max_x - min_x) + 1, (int)(max_y - min_y) + 1));
}


// Returns the union of the shape rectangles a shape vehicle shows across all its facings, relative to the
// draw point, or RECT_NONE when it has no shapes.
static Rect Shape_Rect(UnitTypeClass const * type, ShapeSet const * shapes)
{
	Rect all = RECT_NONE;
	for (int facing = 0; facing < type->Facings; facing++) {
		int const frame = type->StandingFrames > 0 ? type->StartStandFrame + facing * type->StandingFrames
			: type->StartWalkFrame + facing * type->WalkFrames;
		Rect rect = shapes->Get_Rect(frame);
		if (!rect.Is_Valid()) {
			continue;
		}
		rect.X -= shapes->Get_Width() / 2;
		rect.Y -= shapes->Get_Height() / 2;
		all = all.Is_Valid() ? Union(all, rect) : rect;
	}
	return(all);
}


// Frames worked out from a type's image, kept until the type is destroyed.
static std::unordered_map<AbstractClass const *, Rect> & Frame_Cache(void)
{
	static std::unordered_map<AbstractClass const *, Rect> * cache = new std::unordered_map<AbstractClass const *, Rect>;
	return(*cache);
}


// Returns the screen rectangle, relative to the draw point, the frame keeps for the vehicle type: the
// same at every facing, so it does not change size as the vehicle turns.
static Rect Frame_Rect(UnitClass const * unit, SelectionBoxTypeData const & data)
{
	if (data.FrameSize.X > 0 && data.FrameSize.Y > 0) {
		return(Rect(data.FrameOffset.X - data.FrameSize.X / 2, data.FrameOffset.Y - data.FrameSize.Y / 2, data.FrameSize.X, data.FrameSize.Y));
	}
	std::unordered_map<AbstractClass const *, Rect> * cache = &Frame_Cache();
	UnitTypeClass const * type = unit->Class;
	auto found = cache->find(type);
	if (found != cache->end()) {
		return(found->second);
	}
	Rect rect = RECT_NONE;
	if (type->IsVoxel) {
		rect = Voxel_Rect(type);
	} else {
		ShapeSet const * shapes = (ShapeSet const *)unit->Get_Image_Data();
		if (shapes == nullptr) {
			return(RECT_NONE);
		}
		rect = Shape_Rect(type, shapes);
	}
	(*cache)[type] = rect;
	return(rect);
}


/// <summary>
/// Draws the frame selection style for a vehicle type with Ext.SelectionStyle=Frame: corner brackets
/// while the vehicle is selected and a health bar as wide as its shape. Returns false, and draws nothing,
/// for any other object, so the caller draws its normal health bar.
/// </summary>
bool Selection_Box_Draw_Frame(TechnoClass const * techno, Point2D const & point, Rect const & cliprect)
{
	UnitClass const * unit = techno->RTTI == RTTI_UNIT ? (UnitClass const *)techno : nullptr;
	if (unit == nullptr || unit->Class->IsCoreDefender) {
		return(false);
	}
	SelectionBoxTypeData const * data = Types().Find(unit->Class);
	if (data == nullptr || !data->IsFrame) {
		return(false);
	}
	Rect const rect = Frame_Rect(unit, *data);
	if (!rect.Is_Valid()) {
		return(false);
	}

	int const left = point.X + rect.X - 2;
	int const top = point.Y + rect.Y - 2;
	int const right = point.X + rect.X + rect.Width + 1;
	int const bottom = point.Y + rect.Y + rect.Height + 1;

	int const selection_class = unit->LimpetType.Any() ? SELECTION_CLASS_NONE : Class_Of(unit);
	int const thickness = Thickness_Of(selection_class);
	if (unit->IsSelected) {
		int const color = unit->LimpetType.Any() ? NormalDrawer->Convert_Pixel(YELLOW)
			: Selection_Box_Bracket_Color(unit, NormalDrawer->Convert_Pixel(WHITE));
		int const arm = std::max(6, std::min(rect.Width, rect.Height) / 6);
		Draw_Corners(left, top, right, bottom, arm, color, thickness, cliprect);
	}

	// One pip is two pixels wide, as on the normal unit health bar.
	int const count = std::max(1, (right - left - 1) / 2);
	double const ratio = unit->Get_Health_Ratio();
	int const filled = std::clamp((int)(ratio * (double)count), 1, count);
	int shape = 9;
	if (ratio <= Rule->ConditionYellow) {
		shape = 10;
	}
	if (ratio <= Rule->ConditionRed) {
		shape = 11;
	}
	for (int index = 0; index < filled; index++) {
		Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)ObjectTypeClass::PipShapes, shape,
			Point2D(left + 2 + 2 * index, top - 5 - thickness), cliprect, ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER));
	}
	if (!unit->LimpetType.Any()) {
		Selection_Box_Draw_Role_Icon(unit, left + 2 + 2 * count, top - 5 - thickness, cliprect);
	}
	return(true);
}


void Selection_Box_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Classes().Remove(object);
	Frame_Cache().erase(object);
}


void Selection_Box_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, SelectionBoxTypeData & data) {
		s.Serialize(data.Cells);
		s.Serialize(data.IsFrame);
		s.Serialize(data.FrameSize.X);
		s.Serialize(data.FrameSize.Y);
		s.Serialize(data.FrameOffset.X);
		s.Serialize(data.FrameOffset.Y);
	});
	Classes().Serialize(stream, [](SaveStreamClass & s, SelectionClassTypeData & data) {
		s.Serialize(data.Class);
		s.Serialize(data.Icon);
	});
	stream.Serialize(IsDisguiseBlink);
	for (RGBClass & color : ClassColors) {
		int red = color.Get_Red();
		int green = color.Get_Green();
		int blue = color.Get_Blue();
		stream.Serialize(red);
		stream.Serialize(green);
		stream.Serialize(blue);
		color = RGBClass((unsigned char)red, (unsigned char)green, (unsigned char)blue);
	}
}


void Selection_Box_Post_Load(void)
{
	Types().Reindex();
	Classes().Reindex();
}
