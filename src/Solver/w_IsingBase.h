// w_IsingBase.h
// Created on: Feb 26, 2026
// Author: yankai

#ifndef OPENKAI_SOLVER_W_ISING_BASE_H
#define OPENKAI_SOLVER_W_ISING_BASE_H

#include "../Base/w_ModuleBase.h"
#include "../Primitive/VLongBit.h"
#include "../Utility/utilFile.h"

#include <set>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
	struct ISING_JW
	{
		void clear(void)
		{
			m_j = 0;
			m_w.clear();
		}

		void addSpin(int spinIdx)
		{
			m_w.set(spinIdx);
		}

		bool operator<(const ISING_JW &term) const
		{
			return m_w < term.m_w;
		}

		int64_t m_j;
		VLongBit m_w; // Ising spin indices, empty indices as DC term
	};

	class w_IsingBase : public w_ModuleBase
	{
	public:
		w_IsingBase();
		virtual ~w_IsingBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		void clear(void);
		bool readIsingProb(const string &fName, string *pCNF);
		bool decodeIsingProb(const string &cnf);
		double energy(void);
		void printSolution(void);

		void addJw(const ISING_JW &term);
		void sortJw(void);
		ISING_JW *getJw(const VLongBit &spinMask);

		// Return false if the spin already has an assignment.
		bool assignSpin(const VLongBit &spinMask, int8_t spin);
		// Remove any existing assignment for this spin.
		void clearSpinAssign(const VLongBit &spinMask);
		// Return +1 or -1 for an assigned spin and 0 otherwise.
		int8_t getSpinAssign(const VLongBit &spinMask);
		vector<ISING_JW>::iterator findSpinAssign(const VLongBit &spinMask);

	protected:
		string m_fName = "";
		string m_probIsing; // problem input

		int m_nSpin; // spin number
		vector<ISING_JW> m_vJw; // Ising spin interaction terms
		// Each spin has one index in m_w and an assignment of +1 or -1 in m_j.
		vector<ISING_JW> m_vSpinAssign;
	};

}
#endif
