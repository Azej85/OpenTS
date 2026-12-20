/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/voxel_clip.h"
#include "voxdrsys.h"
#include "voxel.hh"
#include <climits>
#include <vector>


static_assert(sizeof(VoxelRenderStruct::ClipPlanes) / sizeof(VoxelRenderStruct::ClipPlanes[0]) == VOXEL_CLIP_PLANES_MAX, "VoxelRenderStruct::ClipPlanes must hold every clip plane.");

static int ClipCount = 0;
static Vector3 ClipNormal[VOXEL_CLIP_PLANES_MAX];
static float ClipOffset[VOXEL_CLIP_PLANES_MAX];
static Matrix3D ClipInverseView;


static Matrix3D Affine_Inverse(Matrix3D const & m)
{
	float const a = m[0].X, b = m[0].Y, c = m[0].Z;
	float const d = m[1].X, e = m[1].Y, f = m[1].Z;
	float const g = m[2].X, h = m[2].Y, i = m[2].Z;
	float const det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
	float const r = (det != 0.0f) ? 1.0f / det : 0.0f;

	Matrix3D inv;
	inv[0].X = (e * i - f * h) * r; inv[0].Y = (c * h - b * i) * r; inv[0].Z = (b * f - c * e) * r;
	inv[1].X = (f * g - d * i) * r; inv[1].Y = (a * i - c * g) * r; inv[1].Z = (c * d - a * f) * r;
	inv[2].X = (d * h - e * g) * r; inv[2].Y = (b * g - a * h) * r; inv[2].Z = (a * e - b * d) * r;
	for (int row = 0; row < 3; row++) {
		inv[row].W = -(inv[row].X * m[0].W + inv[row].Y * m[1].W + inv[row].Z * m[2].W);
	}
	return(inv);
}


void Voxel_Clip_Set(Matrix3D const & view, Vector3 const * normals, float const * offsets, int count)
{
	ClipCount = count < VOXEL_CLIP_PLANES_MAX ? count : VOXEL_CLIP_PLANES_MAX;
	for (int index = 0; index < ClipCount; index++) {
		ClipNormal[index] = normals[index];
		ClipOffset[index] = offsets[index];
	}
	ClipInverseView = Affine_Inverse(view);
}


void Voxel_Clip_Clear(void)
{
	ClipCount = 0;
}


static void Layer_Plane(Matrix3D const & transform, VoxelLibrary::LayerInfoStruct const & info, Vector3 const & normal, float offset, float plane[4])
{

	// Inverse view times transform, written out so the voxel library links without the matrix code.
	Matrix3D model;
	for (int row = 0; row < 3; row++) {
		Vector4 const & left = ClipInverseView[row];
		model[row].X = left.X * transform[0].X + left.Y * transform[1].X + left.Z * transform[2].X;
		model[row].Y = left.X * transform[0].Y + left.Y * transform[1].Y + left.Z * transform[2].Y;
		model[row].Z = left.X * transform[0].Z + left.Y * transform[1].Z + left.Z * transform[2].Z;
		model[row].W = left.X * transform[0].W + left.Y * transform[1].W + left.Z * transform[2].W + left.W;
	}
	float const n[3] = { normal.X, normal.Y, normal.Z };
	float axis[3] = { 0.0f, 0.0f, 0.0f };
	float constant = offset;
	for (int row = 0; row < 3; row++) {
		axis[0] += n[row] * model[row].X;
		axis[1] += n[row] * model[row].Y;
		axis[2] += n[row] * model[row].Z;
		constant += n[row] * model[row].W;
	}

	Vector3 const & low = info.BoxCorner[VOXEL_BOUNDS_BBL];
	Vector3 const & high = info.BoxCorner[VOXEL_BOUNDS_TFR];
	float const lows[3] = { low.X, low.Y, low.Z };
	float const highs[3] = { high.X, high.Y, high.Z };
	int const sizes[3] = { info.XSize, info.YSize, info.ZSize };
	for (int index = 0; index < 3; index++) {
		float const step = sizes[index] > 0 ? (highs[index] - lows[index]) / sizes[index] : 0.0f;
		plane[index] = axis[index] * step;
		constant += axis[index] * (lows[index] + 0.5f * step);
	}
	plane[3] = constant;
}


int Voxel_Clip_Layer_Planes(Matrix3D const & transform, VoxelLibrary::LayerInfoStruct const & info, float planes[][4])
{
	for (int index = 0; index < ClipCount; index++) {
		Layer_Plane(transform, info, ClipNormal[index], ClipOffset[index], planes[index]);
	}
	return(ClipCount);
}


// Whether the voxel at x, y, z survives the planes; base holds each plane's x and y part.
static bool Voxel_Kept(float const planes[][4], int count, float const * base, int z)
{
	if (base[0] + planes[0][2] * z > 0.0f) {
		return(false);
	}
	if (count < 3 || base[1] + planes[1][2] * z <= 0.0f) {
		return(true);
	}
	for (int index = 2; index < count; index++) {
		if (base[index] + planes[index][2] * z > 0.0f) {
			return(false);
		}
	}
	return(true);
}


void Voxel_Clip_Apply(float const planes[][4], int count, VoxelFuncArgumentStruct & arg)
{
	static std::vector<unsigned char> data;
	static std::vector<unsigned int> starts;
	static std::vector<unsigned int> ends;

	int const x_size = arg.XSize;
	int const y_size = arg.YSize;
	int const z_size = arg.ZSize;
	int const columns = x_size * y_size;

	data.clear();
	starts.assign(columns, UINT_MAX);
	ends.assign(columns, UINT_MAX);

	unsigned char colors[256];
	unsigned char normals[256];
	bool keep[256];

	for (int y = 0; y < y_size; y++) {
		for (int x = 0; x < x_size; x++) {
			int const column = x + y * x_size;
			unsigned int const offset = ((unsigned int const *)arg.StartOffset)[column];
			if (offset == UINT_MAX) {
				continue;
			}

			std::fill(std::begin(keep), std::end(keep), false);
			unsigned char const * ptr = arg.DataOffset + offset;
			float base[VOXEL_CLIP_PLANES_MAX];
			for (int index = 0; index < count; index++) {
				base[index] = planes[index][0] * x + planes[index][1] * y + planes[index][3];
			}
			int z = 0;
			while (z < z_size) {
				int const skip = ptr[0];
				int const run = ptr[1];
				ptr += 2;
				if (skip == 0 && run == 0) {
					break;
				}
				z += skip;
				for (int voxel = 0; voxel < run; voxel++, z++, ptr += 2) {
					if (z < z_size && Voxel_Kept(planes, count, base, z)) {
						keep[z] = true;
						colors[z] = ptr[0];
						normals[z] = ptr[1];
					}
				}
				ptr++;
			}

			size_t const begin = data.size();
			bool any = false;
			z = 0;
			while (z < z_size) {
				int skip = 0;
				while (z < z_size && !keep[z]) {
					skip++;
					z++;
				}
				int const first = z;
				while (z < z_size && keep[z]) {
					z++;
				}
				int const run = z - first;
				data.push_back((unsigned char)skip);
				data.push_back((unsigned char)run);
				for (int voxel = first; voxel < first + run; voxel++) {
					data.push_back(colors[voxel]);
					data.push_back(normals[voxel]);
				}
				data.push_back((unsigned char)run);
				any = any || run > 0;
			}

			if (any) {
				starts[column] = (unsigned int)begin;
				ends[column] = (unsigned int)(data.size() - 1);
			} else {
				data.resize(begin);
			}
		}
	}

	if (data.empty()) {
		data.push_back(0);
	}
	arg.StartOffset = (unsigned char *)starts.data();
	arg.EndOffset = (unsigned char *)ends.data();
	arg.DataOffset = data.data();
}
