/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "abstract.h"
#include "savestream.h"

#include <cstddef>
#include <deque>
#include <unordered_map>


/*
 * Data a fork module keeps for engine objects outside their classes, so the classes and their
 * save records stay as upstream has them. An object has an entry only once Fetch made one, and a
 * reference to an entry stays valid until any entry is removed.
 */
template<typename Data>
class SideTable
{
	public:
		Data * Find(AbstractClass const * object)
		{
			auto const found = Index.find(object);
			return(found != Index.end() ? &Entries[found->second].Value : nullptr);
		}

		Data const * Find(AbstractClass const * object) const
		{
			auto const found = Index.find(object);
			return(found != Index.end() ? &Entries[found->second].Value : nullptr);
		}

		Data & Fetch(AbstractClass const * object)
		{
			Data * data = Find(object);
			if (data != nullptr) {
				return(*data);
			}
			Index[object] = Entries.size();
			Entries.push_back(Entry{const_cast<AbstractClass *>(object), Data{}});
			return(Entries.back().Value);
		}

		void Remove(AbstractClass const * object)
		{
			auto const found = Index.find(object);
			if (found == Index.end()) {
				return;
			}
			std::size_t const slot = found->second;
			Index.erase(found);
			if (slot + 1 != Entries.size()) {
				Entries[slot] = std::move(Entries.back());
				Index[Entries[slot].Object] = slot;
			}
			Entries.pop_back();
		}

		void Clear(void)
		{
			Entries.clear();
			Index.clear();
		}

		template<typename F>
		void For_Each(F && func)
		{
			for (Entry & entry : Entries) {
				func(entry.Object, entry.Value);
			}
		}

		// Loaded entries are found only after Reindex, once the load has resolved their objects.
		template<typename F>
		void Serialize(SaveStreamClass & stream, F && fields)
		{
			int count = (int)Entries.size();
			stream.Serialize(count);
			if (stream.Is_Loading()) {
				Index.clear();
				if (!stream.Fits(count, 1) || !stream.Reserve(Entries, count)) {
					return;
				}
			}
			for (Entry & entry : Entries) {
				stream.Serialize(entry.Object);
				fields(stream, entry.Value);
			}
		}

		void Reindex(void)
		{
			Index.clear();
			for (std::size_t slot = 0; slot < Entries.size(); slot++) {
				Index[Entries[slot].Object] = slot;
			}
		}

	private:
		struct Entry {
			AbstractClass * Object = nullptr;
			Data Value {};
		};

		std::deque<Entry> Entries;
		std::unordered_map<AbstractClass const *, std::size_t> Index;
};
