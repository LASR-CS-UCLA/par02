#include "sim.hh"
#include <math.h>
#include <stdlib.h>
#include <time.h>
#include "globdefs.h"
#include "SDL.h"
#include "/usr/local/include/Kyra/engine/kyra.h"
#include <iostream.h>

/* Table of Contents
 *
 * int          get_pos_x();
 * int          get_pos_y();
 * int          get_head_theta();
 * double       get_vel_s();
 *
 * bool         is_it();
 *
 *              Sim();
 *              Sim(int pos_x_, int pos_y_, int head_theta_, double vel_s_,
 *                  bool it_flag_);
 *              ~Sim();
 *
 * void         add_neighbor(Sim neighbor);
 * 
 * void         update();
 */

double Sim::get_x() const
  {
    return pos_x;
  }

double Sim::get_y() const
  {
    return pos_y;
  }

double Sim::get_head_theta() const
  {
    return head_theta;
  }

double Sim::get_vel_s() const
  {
    return vel_s;
  }

KrSprite* Sim::get_particle() const
  {
    return particle;
  }

KrSprite* Sim::get_shadow() const
  {
    return shadow;
  }

bool Sim::is_it() const
  {
    return it_flag;
  }

Sim::Sim(double pos_x_,
	 double pos_y_,
	 KrSpriteResource* particleRes,
	 KrEngine* engine_) 
  : engine(engine_),
    vel_s(0.0),
    it_flag(false)
  {  
    GlRandom random;
    
    draws = false;

    KrColorTransform colorXForm, shadowXForm;

    neighbor_sims = new SimLink();

    pos_x = pos_x_;
    pos_y = pos_y_;

    cout << "Placing sim at (" << pos_x << ", " << pos_y << ")" << endl;

    head_theta = random.Rand( MAX_RGB_VALUE ) * 2.0 * M_PI / MAX_RGB_VALUE;

    particle = new KrSprite( particleRes );
    particle->SetPos((int) pos_x, (int) pos_y );
    shadow = new KrSprite( particleRes );
    shadow->SetPos((int) pos_x-(int)SHADOW_DISTANCE, 
		   (int) pos_y-(int)SHADOW_DISTANCE );
    
    engine->Tree()->AddNode( 0, particle );
    engine->Tree()->AddNode( 0, shadow );

    colorR = random.Rand( MAX_RGB_VALUE );
    colorG = random.Rand( MAX_RGB_VALUE );
    colorB = random.Rand( MAX_RGB_VALUE );

    colorXForm.SetRed( colorR, 0 );
    colorXForm.SetGreen( colorG, 0 );
    colorXForm.SetBlue( colorB, 0 );

    particle->SetColor( colorXForm );

    shadowXForm.SetRed( 0, 0 );
    shadowXForm.SetGreen( 0, 0 );
    shadowXForm.SetBlue( 0, 0 );

    shadow->SetColor( shadowXForm );

  }

Sim::Sim(double pos_x_, 
	 double pos_y_, 
	 double head_theta_, 
	 double vel_s_, 
	 bool it_flag_,
	 int colorR_,
	 int colorG_,
	 int colorB_,
	 KrSpriteResource* particleRes,
	 KrEngine* engine_,
	 bool draw
)
  : engine(engine_),
    pos_x(pos_x_),
    pos_y(pos_y_),
    head_theta(head_theta_),
    vel_s(vel_s_),
    it_flag(it_flag_),
    colorR(colorR_),
    colorG(colorG_),
    colorB(colorB_)
  {
    draws = draw;
    KrColorTransform colorXForm, shadowXForm;

    neighbor_sims = new SimLink();
    
    if(draw) {
      cout << "adding sim with R = " << colorR << " G = " << colorG
	   << " B = " << colorB << endl;
      particle = new KrSprite( particleRes );
      particle->SetPos((int) pos_x,(int) pos_y );
      shadow = new KrSprite( particleRes );
      shadow->SetPos((int) pos_x-(int)SHADOW_DISTANCE,
		     (int) pos_y-(int)SHADOW_DISTANCE );
      
      engine->Tree()->AddNode( 0, this->particle );
      engine->Tree()->AddNode( 0, this->shadow );
      
      colorXForm.SetRed( colorR , 0 );
      colorXForm.SetGreen( colorG , 0 );
      colorXForm.SetBlue( colorB , 0 );
      
      particle->SetColor( colorXForm );
      
      shadowXForm.SetRed( 0, 0 );
      shadowXForm.SetGreen( 0, 0 );
      shadowXForm.SetBlue( 0, 0 );
      
      shadow->SetColor( shadowXForm );
    }
  }

Sim::Sim(const Sim* sim_, 
	 KrSpriteResource* particleRes,
	 KrEngine* engine_,
	 bool draw)
  : engine(engine_),
    pos_x(sim_->pos_x),
    pos_y(sim_->pos_y),
    head_theta(sim_->head_theta),
    vel_s(sim_->vel_s),
    it_flag(sim_->it_flag),
    colorR(sim_->colorR),
    colorG(sim_->colorG),
    colorB(sim_->colorB)
  {
    KrColorTransform colorXForm, shadowXForm;

    neighbor_sims = new SimLink();

    draws = draw;

    if(draw) {
      particle = new KrSprite( particleRes );
      particle->SetPos((int) pos_x,(int) pos_y );
      //      shadow = new KrSprite( particleRes );
      //      shadow->SetPos((int) pos_x-(int)SHADOW_DISTANCE, 
      //		     (int) pos_y-(int)SHADOW_DISTANCE );
      
      engine->Tree()->AddNode( 0, particle );
      //      engine->Tree()->AddNode( 0, shadow );
      
      colorXForm.SetRed( colorR , 0 );
      colorXForm.SetGreen( colorG , 0 );
      colorXForm.SetBlue( colorB , 0 );
      
      particle->SetColor( colorXForm );
      
      shadowXForm.SetRed( 0, 0 );
      shadowXForm.SetGreen( 0, 0 );
      shadowXForm.SetBlue( 0, 0 );

      //      shadow->SetColor( shadowXForm );
    }
  }

Sim::~Sim()
  {
    if (draws)
    engine->Tree()->DeleteNode( particle );
    cout << "killing sim with R = " << colorR << " G = " << colorG
	 << " B = " << colorB << endl;
  }

double Sim::distance(Sim* neighbor)
  {
    return sqrt((pos_x - neighbor->pos_x)*(pos_x - neighbor->pos_x)
		+(pos_y - neighbor->pos_y)*(pos_y - neighbor->pos_y));
  }


void Sim::add_neighbor(Sim* neighbor)
  {
    neighbor_sims->push_back (neighbor);
  }

void Sim::update()
  {
    Sim* tempsim;
    double tempx = 0;
    double tempy = 0;
    double tempaffect = 0;
    
    double temptheta = 0;
    
    double v_x = vel_s * cos(head_theta);
    double v_y = vel_s * sin(head_theta);

    double  affect_x = 0;
    double  affect_y = 0;
    
    double tempdist;

    bool rand_move = false;
    bool neighsims = true;

    cout << "moving from (" << pos_x << ", "<< pos_y << ")" << endl;

    srand( time (NULL));

    if(neighbor_sims->isEmpty())
      {
	if (rand() <= (RAND_MAX/4))
	  rand_move = true;
	neighsims = false;
	tempaffect = 0;
      }

    while(!(neighbor_sims->isEmpty()))
      {	tempsim = neighbor_sims->front();

      tempdist = distance(tempsim);

	if( tempdist <= (SPRITE_WIDTH/2+WIDTH_BUFFER))
	    {
	      vel_s *= (SPRITE_WIDTH/2.0+WIDTH_BUFFER - tempdist)
		/(SPRITE_WIDTH/2.0+WIDTH_BUFFER);
	      if (tempdist <= (SPRITE_WIDTH/2.0 + 0.5))
		if (it_flag)
		  it_flag = false;
		else if (tempsim->is_it())
		  {
		    it_flag = true;
		    vel_s = -2;
		  }
	    }


	tempaffect = pos_x-tempsim->pos_x;
	if (tempaffect != 0)
	affect_x += ATTRACTION*(SIGHT_RADIUS-abs((int) tempaffect))
	  /SIGHT_RADIUS*(((int)tempaffect)/abs((int)tempaffect));

	tempaffect = pos_y-tempsim->pos_y;

	if (tempaffect != 0)
        affect_y += ATTRACTION*(SIGHT_RADIUS-abs((int) tempaffect))
	  /SIGHT_RADIUS*(((int)tempaffect)/abs((int)tempaffect));

	neighbor_sims->pop_front();
      }
    
    if (neighsims)
      {
	// overloading tempx to mean the new desired x heading
	
	tempx = pos_x + affect_x;

	cout << "tempx=" << tempx;
	
	// ditto tempy
	
	tempy = pos_y + affect_y;
	cout << " tempy=" << tempy;
	
	if (!(v_x == 0 && v_y == 0 && affect_x == 0 && affect_y == 0))
	temptheta = acos((affect_x*v_x + affect_y*v_y)
			 /(sqrt(v_x*v_x+v_y*v_y)
			   *sqrt(affect_x*affect_x+affect_y*affect_y)));
	else
	  temptheta = 0;

	cout << " temptheta=" << temptheta << endl;
      }
	
    if (rand_move)
      {
	temptheta = M_PI/6;
	affect_x = -1;
      }
      
    if (temptheta > (M_PI/6))
      temptheta = M_PI/6;

    if ((affect_x*v_y+affect_y*v_x) > 0)
      temptheta += head_theta;
    else
      temptheta -= head_theta;

    head_theta = temptheta;

    if (vel_s < MAX_VEL)
      vel_s += ACCELERATION;

    pos_x += vel_s * cos(head_theta);
    pos_y += vel_s * sin(head_theta);

    if (pos_x < 0)
      pos_x = 0;
    else if (pos_x > SCREEN_SIZE_X )
      pos_x = SCREEN_SIZE_X;
    if (pos_y < 0)
      pos_y = 0;
    else if (pos_y > SCREEN_SIZE_Y )
      pos_y = SCREEN_SIZE_Y;

    cout << "to (" << pos_x << ", " << pos_y << ")" << endl;

    particle->SetPos( (int) pos_x, (int) pos_y );
//    shadow->SetPos( (int) (pos_x - (SHADOW_DISTANCE * cos(head_theta))),
//		    (int) (pos_y - (SHADOW_DISTANCE * sin(head_theta))) );

  }

 bool SimLink::isEmpty(void) {
   return (sim == NULL);
 }

 void SimLink::push_back(Sim* sim_) { 
   if (sim==NULL) {
     sim=sim_; 
   }
   else { if (next==NULL) {
     next = new SimLink();
   }
   next->push_back(sim_);
   }

   simcount++;
 }

 Sim* SimLink::front(void) {

   return sim;

 }

 Sim* SimLink::pop_front(void) {

   if (!isEmpty()) {

     simcount--;

     Sim* tempsim;  
     tempsim = sim; 
     
     if (next != NULL) {
       sim = next->sim; 
       if (sim == NULL)
	 delete next;
       else
	 next->pop_front();
     }
     else
       sim = NULL;
     
     return tempsim;

   } else {

     return NULL;
     
   }
 }
