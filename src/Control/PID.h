/*
 * PIDctrl.h
 *
 *  Created on: May 18, 2018
 *      Author: yankai
 */

#ifndef OPENKAI_CONTROL_PID_H
#define OPENKAI_CONTROL_PID_H

#include "../Base/Base.h"
#include "../UI/w_Console.h"

namespace kai
{

	class PID : public Base
	{
	public:
		PID();
		virtual ~PID() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual float update(float v, float sp, float dT);
		virtual double o(void);
		virtual void console(void *pConsole) override;
		virtual void reset(void);

		float getP(void);
		void setP(float p);
		float getI(void);
		void setI(float i);
		float getImax(void);
		void setImax(float iMax);
		float getD(void);
		void setD(float d);

		Vector2f getRangeIn(void);
		void setRangeIn(const Vector2f &vRin);

		Vector2f getRangeOut(void);
		void setRangeOut(const Vector2f &vRout);

	protected:
		float m_p = 0;
		float m_i = 0;
		float m_iMax = 0;
		float m_d = 0;

		float m_vVar;
		float m_vSetPoint;
		float m_e;
		float m_eOld;
		float m_eI; // e integration

		float m_vOut;
		Vector2f m_vRin = Vector2f::Zero();
		Vector2f m_vRout = Vector2f::Zero();
	};

}
#endif
