#include <iostream>
#include <string>
#include <math.h>
int main()
{
    #define dt 0.0001
    #define iterations 1000000000
    #define printInterval iterations / 100
    
    const double k{401};
    const double A{1};
    const double l{1};
    double T_1{275};
    double T_2{373};
    double Q = 0;
    
    double m_1 = 10e6;
    double c_1 = 4.184;
    double m_2 = 10e6;
    double c_2 = 4.184;
    
    for(int n = 0; n < iterations; n++)
    {
      double Q_step = (k * A * (T_2 - T_1)) / l * dt;
      Q += Q_step;
      
      T_2 = T_2 - (Q_step / (m_2 * c_2));
      T_1 = T_1 + (Q_step / (m_1 * c_1));
      if(n % (printInterval) == 9)
        std::cerr << Q << ", " << T_2 - T_1 << "\n";
    }
}
