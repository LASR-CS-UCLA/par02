#ifndef SIM_HH
#define SIM_HH

//#include <list>
#include "/usr/local/include/Kyra/engine/kyra.h"

// The following class is defined in this file

class Sim;
class SimLink;

// Definition of class

class Sim
  {
  
  public:

    double       get_x() const;
    double       get_y() const;

    double       get_head_theta() const;
    double       get_vel_s() const;

    int get_colorR() const { return colorR; }
    int get_colorG() const { return colorG; }
    int get_colorB() const { return colorB; }

    KrSprite*    get_particle() const;
    KrSprite*    get_shadow() const;

    bool         is_it() const;
    void         set_it(bool new_it);

    double       distance(Sim* neighbor);


    void         add_neighbor(Sim* neighbor);

    void         update();

    void         finalize_update();

                 Sim(double pos_x_, double pos_y_,
		     KrSpriteResource* particleRes, KrEngine* engine_);
                 Sim(double pos_x_, double pos_y_, double head_theta_, 
		     double vel_s_, bool it_flag_, int colorR_, int colorG_, 
		     int colorB_, KrSpriteResource* particleRes, 
		     KrEngine* engine_, bool draw);
                 Sim(const Sim* sim_, KrSpriteResource* particleRes,
		     KrEngine* engine_, bool draw);

                 ~Sim();

  private:

    KrSprite*    particle;
    KrSprite*    shadow;

    KrEngine*    engine;

    double       pos_x, temp_pos_x;
    double       pos_y, temp_pos_y; 
    double       head_theta, temp_head_theta;

    int          waver, waver_flag;

    double       vel_s;

    bool         it_flag, temp_it_flag;
    bool draws;


    int flash;

    int          colorR;
    int          colorG;
    int          colorB;

    int          chaseR;
    int          chaseG;
    int          chaseB;
    double       chasedist;

    SimLink*      neighbor_sims;

  };

class SimLink
  {
  public:

    SimLink(void); 
    ~SimLink(void) {}

    bool isEmpty(void);
    void push_back(Sim* sim_);

    int getcount() { return simcount; }

    Sim* front(void);
    Sim* pop_front(void);

  private:
    int simcount;
    
    Sim* sim;
    SimLink* next;

};


#endif
