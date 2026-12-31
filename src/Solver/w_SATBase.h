// w_SATBase.h
// Created on: Oct 10, 2025
// Author: yankai

#ifndef OPENKAI_SOLVER_W_SAT_BASE_H
#define OPENKAI_SOLVER_W_SAT_BASE_H

#include "../Base/w_ModuleBase.h"
#include "../Utility/utilFile.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
	struct BOOLEAN_VAR
	{
		int8_t m_v = 0; // 0/1 = true/false

		void assign(int v)
		{
			m_v = v;
		}

		int v(void)
		{
			return m_v;
		}
	};

	struct SAT_CLAUSE
	{
		vector<int> m_vL; // var index from 1, +/- sign = negation

		void clear(void)
		{
			m_vL.clear();
		}

		void addLiteral(int literal)
		{
			m_vL.push_back(literal);
		}

		int getLiteral(int i) const
		{
			OPENKAI_RETURN_IF(i < 0, 0);
			OPENKAI_RETURN_IF(static_cast<size_t>(i) >= m_vL.size(), 0);

			return m_vL[i];
		}
	};

	class w_SATBase : public w_ModuleBase
	{
	public:
		w_SATBase();
		virtual ~w_SATBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		void clear(void);
		bool readCNF(const string &fName, string *pCNF);
		bool decodeCNF(const string &cnf);

		bool bSatisfied(void);
		void printSolution(void);

		BOOLEAN_VAR *getVar(int i);
		int getNvar(void);
		SAT_CLAUSE *getClause(int i);
		int getNclause(void);

	protected:
		string m_fName = "";
		string m_cnf; // problem input

		vector<BOOLEAN_VAR> m_vV; // variable idx = CNF var idx - 1
		vector<SAT_CLAUSE> m_vC;  // clauses
	};

}
#endif
