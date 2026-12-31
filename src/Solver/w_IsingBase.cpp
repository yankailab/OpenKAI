// w_IsingBase.cpp
// Created on: Feb 26, 2026
// Author: yankai

#include "w_IsingBase.h"

namespace kai
{
	w_IsingBase::w_IsingBase()
	{
		clear();
	}

	w_IsingBase::~w_IsingBase()
	{
		clear();
	}

	bool w_IsingBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "fName", m_fName);

		return true;
	}

	bool w_IsingBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["fName"] = m_fName;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_IsingBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		return true;
	}

	bool w_IsingBase::check(void)
	{
		return w_ModuleBase::check();
	}

	void w_IsingBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
	}

	void w_IsingBase::clear(void)
	{
		m_probIsing = "";
		m_nSpin = 0;
		m_vSpinAssign.clear();
		m_vJw.clear();
	}

	bool w_IsingBase::readIsingProb(const string &fName, string *pIsing)
	{
		NULL_F(pIsing);

		IF_F(!readFile(fName, pIsing, "\n"));
		IF_F(pIsing->empty());

		return true;
	}

	bool w_IsingBase::decodeIsingProb(const string &probIsing)
	{
		IF_F(probIsing.empty());

		// probIsing file input
		vector<string> vLines = splitBy(probIsing, '\n');

		size_t lineIdx;

		// find header
		int nT;
		for (lineIdx = 0; lineIdx < vLines.size(); lineIdx++)
		{
			IF_CONT(vLines[lineIdx].empty());

			// header format
			// c comment
			// p Ising <Ising spin number> <Ising term number>
			vector<string> vL = splitBy(vLines[lineIdx], ' ');
			IF_CONT(vL[0] == "c");
			IF_CONT(vL[0] != "p");

			IF_F(vL[1] != "Ising");

			m_nSpin = atoi(vL[2].c_str());
			nT = atoi(vL[3].c_str());
			break;
		}

		IF_F((m_nSpin <= 0) || (nT <= 0));

		// Ising terms
		ISING_JW term;
		std::set<VLongBit> setJw;

		for (lineIdx++; lineIdx < vLines.size(); lineIdx++)
		{
			IF_CONT(vLines[lineIdx].empty());

			// line format
			// <Ising interaction J> <Ising interaction spin indices> 0
			// Lack of <Ising interaction J> term means DC term in Ising

			vector<string> vL = splitBy(vLines[lineIdx], ' ');
			IF_CONT(vL.size() < 2);
			IF_CONT(vL[0] == "c");
			IF_CONT(vL[0] == "p");

			term.clear();
			term.m_j = atoll(vL[0].c_str());
			int iL = 1;
			while (static_cast<size_t>(iL) < vL.size() && vL[iL] != "0")
			{
				const int spinIdx = atoi(vL[iL++].c_str());
				IF_Le_F(spinIdx > m_nSpin, "Spin exceeds max index, line: " + i2str(lineIdx));
				term.addSpin(spinIdx);
			}

			IF_Le_F(!setJw.insert(term.m_w).second,
			        "Ising term re-defined, line: " + i2str(lineIdx));

			m_vJw.push_back(term);
		}

		return true;
	}

	double w_IsingBase::energy(void)
	{
		double totalEnergy = 0;
		vector<int64_t> vSpinJ(m_nSpin + 1, 0);
		for (const ISING_JW &term : m_vSpinAssign)
		{
			const vector<uint64_t> &vP = term.m_w.getVp();
			IF_CONT(vP.size() != 1);
			IF_CONT(vP[0] > static_cast<uint64_t>(m_nSpin));

			vSpinJ[vP[0]] = term.m_j;
		}

		for (size_t termIdx = 0; termIdx < m_vJw.size(); termIdx++)
		{
			ISING_JW *pJw = &m_vJw[termIdx];
			VLongBit *pWb = &pJw->m_w;

			int64_t interaction = pJw->m_j;
			for (uint64_t spinIdx : pWb->getVp())
			{
				if (spinIdx > static_cast<uint64_t>(m_nSpin))
				{
					interaction = 0;
					break;
				}

				const int64_t sJ = vSpinJ[spinIdx];
				if (!sJ)
				{
					interaction = 0;
					break;
				}

				interaction *= sJ;
			}

			totalEnergy += interaction;
		}

		LOG_I("Energy: " + lf2str(totalEnergy));
		return totalEnergy;
	}

	void w_IsingBase::printSolution(void)
	{
		string solution = "";
		solution.reserve(m_vSpinAssign.size() * 4);
		for (const ISING_JW &term : m_vSpinAssign)
		{
			const vector<uint64_t> &vP = term.m_w.getVp();
			IF_CONT(vP.size() != 1);

			if (term.m_j < 0)
			{
				solution += "-";
			}

			solution += i2str(static_cast<int>(vP[0])) + " ";
		}

		LOG_I("Assign: " + solution);
	}

	void w_IsingBase::addJw(const ISING_JW &term)
	{
		for (ISING_JW currentTerm : m_vJw)
		{
			IF_CONT(term.m_w != currentTerm.m_w);

			currentTerm.m_j += term.m_j;
			return;
		}

		m_vJw.push_back(term);
	}

	void w_IsingBase::sortJw(void)
	{
		std::sort(m_vJw.begin(), m_vJw.end());
	}

	ISING_JW *w_IsingBase::getJw(const VLongBit &spinMask)
	{
		for (size_t i = 0; i < m_vJw.size(); i++)
		{
			ISING_JW *pJw = &m_vJw[i];
			IF_CONT(pJw->m_w != spinMask);

			return pJw;
		}

		return nullptr;
	}

	bool w_IsingBase::assignSpin(const VLongBit &spinMask, int8_t spin)
	{
		auto it = findSpinAssign(spinMask);
		IF_F(it != m_vSpinAssign.end());

		ISING_JW term;
		term.m_w = spinMask;
		term.m_j = spin;
		m_vSpinAssign.insert(it, term);

		return true;
	}

	void w_IsingBase::clearSpinAssign(const VLongBit &spinMask)
	{
		auto it = findSpinAssign(spinMask);
		IF_(it == m_vSpinAssign.end());

		m_vSpinAssign.erase(it);
	}

	int8_t w_IsingBase::getSpinAssign(const VLongBit &spinMask)
	{
		auto it = findSpinAssign(spinMask);
		OPENKAI_RETURN_IF(it == m_vSpinAssign.end(), 0);

		return static_cast<int8_t>(it->m_j);
	}

	vector<ISING_JW>::iterator w_IsingBase::findSpinAssign(const VLongBit &spinMask)
	{
		for (auto it = m_vSpinAssign.begin(); it != m_vSpinAssign.end(); ++it)
		{
			IF_CONT(it->m_w != spinMask);

			return it;
		}

		return m_vSpinAssign.end();
	}

}
