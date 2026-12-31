// w_SATBase.cpp
// Created on: Jul 11, 2025
// Author: yankai

#include "w_SATBase.h"

namespace kai
{

	w_SATBase::w_SATBase()
	{
		clear();
	}

	w_SATBase::~w_SATBase()
	{
		clear();
	}

	bool w_SATBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "fName", m_fName);

		return true;
	}

	bool w_SATBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["fName"] = m_fName;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_SATBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		return true;
	}

	bool w_SATBase::check(void)
	{
		return w_ModuleBase::check();
	}

	void w_SATBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
	}

	void w_SATBase::clear(void)
	{
		m_cnf = "";
		m_vV.clear();
		m_vC.clear();
	}

	bool w_SATBase::readCNF(const string &fName, string *pCNF)
	{
		NULL_F(pCNF);

		IF_F(!readFile(fName, pCNF, "\n"));
		IF_F(pCNF->empty());

		return true;
	}

	bool w_SATBase::decodeCNF(const string &cnf)
	{
		IF_F(cnf.empty());

		// cnf file input
		vector<string> vLines = splitBy(cnf, '\n');

		size_t lineIdx;

		// find header
		int nV = 0;
		int nC = 0;
		for (lineIdx = 0; lineIdx < vLines.size(); lineIdx++)
		{
			IF_CONT(vLines[lineIdx].empty());

			// p cnf <variables> <clauses>
			vector<string> vL = splitBy(vLines[lineIdx], ' ');
			IF_CONT(vL[0] == "c");
			IF_CONT(vL[0] != "p");

			IF_F(vL[1] != "cnf");

			nV = atoi(vL[2].c_str());
			nC = atoi(vL[3].c_str());
			break;
		}

		IF_F((nV <= 0) || (nC <= 0));

		// allocate
		m_vV.reserve(nV);
		m_vV.resize(nV);

		// clauses
		for (lineIdx++; lineIdx < vLines.size(); lineIdx++)
		{
			IF_CONT(vLines[lineIdx].empty());

			vector<string> vL = splitBy(vLines[lineIdx], ' ');
			IF_CONT(vL[0] == "c");
			IF_CONT(vL[0] == "p");

			SAT_CLAUSE clause;
			clause.clear();

			int iL = 0;
			while (vL[iL] != "0")
			{
				const int literal = atoi(vL[iL++].c_str());
				IF_Le_F((literal == 0) || (abs(literal) > nV),
				        "Invalid Literal idx in line: " + i2str(lineIdx) +
				            ", Literal: " + i2str(literal));
				clause.addLiteral(literal);
			}
			IF_CONT(iL <= 0);

			m_vC.push_back(clause);
		}

		return true;
	}

	bool w_SATBase::bSatisfied(void)
	{
		int nS = 0;
		for (size_t clauseIdx = 0; clauseIdx < m_vC.size(); clauseIdx++)
		{
			SAT_CLAUSE *pC = &m_vC[clauseIdx];
			int nT = 0;

			for (size_t j = 0; j < pC->m_vL.size(); j++)
			{
				int literal = pC->getLiteral(j);
				IF_F(literal == 0); // error

				const int value = m_vV[abs(literal)].value();
				nT += (literal < 0) ? 1 - value : value;

				if (nT > 0)
				{
					break;
				}
			}

			if (nT <= 0)
			{
				LOG_I("Unsatified: " + i2str(clauseIdx));
			}
			else
			{
				nS++;
			}
		}

		OPENKAI_RETURN_IF(static_cast<size_t>(nS) >= m_vC.size(), true);

		return false;
	}

	void w_SATBase::printSolution(void)
	{
		string solution = "";
		for (size_t i = 1; i < m_vV.size(); i++)
		{
			const int value = m_vV[i].value();
			solution += i2str(value) + " ";
		}

		LOG_I("Assign: " + solution);
	}

	BOOLEAN_VAR *w_SATBase::getVar(int idx)
	{
		IF_N(idx < 1); // var idx starts from 1
		IF_N(m_vV.size() <= static_cast<size_t>(idx));

		return &m_vV[idx];
	}

	int w_SATBase::getNvar(void)
	{
		return m_vV.size();
	}

	SAT_CLAUSE *w_SATBase::getClause(int idx)
	{
		IF_N(idx < 0);
		IF_N(m_vC.size() <= static_cast<size_t>(idx));

		return &m_vC[idx];
	}

	int w_SATBase::getNclause(void)
	{
		return m_vC.size();
	}

}
