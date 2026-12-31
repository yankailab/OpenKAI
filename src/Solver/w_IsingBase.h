/*
 * w_IsingBase.h
 *
 *  Created on: Feb 26, 2026
 *      Author: yankai
 */

#ifndef OPENKAI_SOLVER_W_ISING_BASE_H
#define OPENKAI_SOLVER_W_ISING_BASE_H

#include "../Base/w_ModuleBase.h"
#include "../Primitive/VLongBit.h"
#include "../Utility/utilFile.h"
#include <set>

namespace kai
{
	struct ISING_JW
	{
		int64_t m_j;
		VLongBit m_w; // Ising spin indices, empty indices as DC term

		void clear(void)
		{
			m_j = 0;
			m_w.clear();
		}

		void addSpin(int i)
		{
			m_w.set(i);
		}

		bool operator<(const ISING_JW &term) const
		{
			return m_w < term.m_w;
		}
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
		ISING_JW *getJw(const VLongBit &w);

		bool assignSpin(const VLongBit &w, int8_t s);	// return true if added assignment into m_vSpinAssign, false if already assigned
		void clearSpinAssign(const VLongBit &w);	// delete the element in m_vSpinAssign if existed for w
		int8_t getSpinAssign(const VLongBit &w);	// return the assignment +1/-1 from m_vSpinAssign if existed, return 0 if not assigned in m_vSpinAssign
		vector<ISING_JW>::iterator findSpinAssign(const VLongBit &w);

	protected:
		string m_fName = "";
		string m_probIsing; 			// problem input

		int m_nSpin;					// spin number
		vector<ISING_JW> m_vJw; 		// Ising spin interaction terms
		vector<ISING_JW> m_vSpinAssign;	// Ising spin assignment, m_w of single index for single spin assignment, m_j = +1/-1 as its assignment
	};

}
#endif
