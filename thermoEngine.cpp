#include <iostream>
#include <string>
#include <math.h>

#define dt 1e-4
#define iterations 10 * 6000 * (1 / dt)
#define printInterval iterations / 100
    
#define SBConstant 5.67037442e-8

#define TIME_V_HEAT

/* CUP HAS A VOLUME OF 100 mL, assuming perfect frustum, top radius at 3.683 cm, bottom radius at 2.286 cm and height of 9.906 cm
leads to height of 4.6377122406 cm from base, 2.94004 cm radius, 27.1554091682 cm^2 surface area (assuming no meniscus)*/
void fourierLaw()
{
        
    const double k{1};
    const double A{1};
    const double l{1};
    double T_1{273.15};
    double T_2{373.15};
    double Q = 0;
    
    double m_1 = 13000;
    double c_1 = 4.184;
    double m_2 = 1500;
    double c_2 = 4.184;
    
    for(int n = 0; n < iterations; n++)
    {
        double Q_step = (k * A * (T_2 - T_1)) / l * dt;
        Q += Q_step;
        
        T_2 = T_2 - (Q_step / (m_2 * c_2));
        T_1 = T_1 + (Q_step / (m_1 * c_1));
        if(n % int(printInterval) == 9)
        {
            #ifdef HEAT_V_GRADIENT
            std::cerr << Q << ", " << T_2 - T_1 << "\n";
            #endif
            
            #ifdef TIME_V_HEAT
            std::cerr << double(n) * dt << ", " << Q << "\n";
            #endif
        }
    }
}

void stefanBoltzmann()
{
    const double emissivity{1};
    const double area{1};
    double T_obj = 1e4;
    double T_surr = 300;
    double Q = 0;
    
    double m_surr = 1000;
    double c_surr = 0.385;
    double m_obj = 1000;
    double c_obj = 0.385;
    
    for(int n = 0; n < iterations; n++)
    {
        double Q_step = emissivity * SBConstant * area * (pow(T_obj, 4) - pow(T_surr, 4)) * dt;
        Q += Q_step;
        
        T_obj = T_obj - (Q_step / (m_obj * c_obj));
        T_surr = T_surr + (Q_step / (m_surr * c_surr));
        if(n % int(printInterval) == 9)
            std::cerr << Q << ", " << T_obj - T_surr << "\n";
    }
}

int main()
{
    fourierLaw();
}
