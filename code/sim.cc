#include "sim.hh"
#include <math.h>
#include <stdlib.h>
#include <time.h>
#include "globdefs.h"
#include "SDL.h"
#include "/usr/local/include/Kyra/engine/kyra.h"
#include <iostream.h>



KrColorTransform white;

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

void Sim::set_it(bool new_it)
  {
    if (new_it) {
      vel_s = -ACCELERATION;
      if(draws) {
	flash = 2;
	particle->SetScale( 1.5, 1.5, 0 );    
      }
    } else {
      if(draws) {
	KrColorTransform color;

	color.SetRed( colorR , 0 );
	color.SetGreen( colorG, 0 );
	color.SetBlue( colorB, 0 );
	particle->SetScale( 1, 1, 0 );
	particle->SetColor( color );
      }

      it_flag = new_it;
      flash = 1;
    }


    temp_it_flag = new_it;
  }

Sim::Sim(double pos_x_,
	 double pos_y_,
	 KrSpriteResource* particleRes,
	 KrEngine* engine_) 
  : engine(engine_),
    vel_s(0.0),
    it_flag(false),
    temp_it_flag(false)
  {  
    GlRandom random;
    
    draws = false;

    KrColorTransform colorXForm, shadowXForm;

    neighbor_sims = new SimLink();

    pos_x = pos_x_;
    pos_y = pos_y_;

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
    waver = 0;
    waver_flag = 0;
    flash = 0;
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
    temp_it_flag(it_flag_),
    colorR(colorR_),
    colorG(colorG_),
    colorB(colorB_)
  {
    draws = draw;
    KrColorTransform colorXForm, shadowXForm;

    neighbor_sims = new SimLink();
    
    white.SetRed( 255, 0 );
    white.SetGreen( 255, 0 );
    white.SetBlue( 255, 0 );

    if(draw) {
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
    else {
      temp_pos_x = pos_x;
      temp_pos_y = pos_y;
      temp_head_theta = head_theta;
      temp_it_flag = it_flag;
    }
    waver = 0;
    waver_flag = 0;
    flash = 0;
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
    temp_it_flag(sim_->it_flag),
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
      shadow = new KrSprite( particleRes );
      shadow->SetPos((int) pos_x-(int)SHADOW_DISTANCE, 
      		     (int) pos_y-(int)SHADOW_DISTANCE );

      particle->SetScale(1.25, 1.25);
      shadow->SetScale(1.25, 1.25);
      
      engine->Tree()->AddNode( 0, particle );
      engine->Tree()->AddNode( 0, shadow );
      
      colorXForm.SetRed( colorR , 0 );
      colorXForm.SetGreen( colorG , 0 );
      colorXForm.SetBlue( colorB , 0 );
      
      particle->SetColor( colorXForm );
      
      shadowXForm.SetRed( 0, 0 );
      shadowXForm.SetGreen( 0, 0 );
      shadowXForm.SetBlue( 0, 0 );

      shadow->SetColor( shadowXForm );
    }
    waver = 0;
    waver_flag = 0;
    flash = 0;
  }

Sim::~Sim()
  {
    if (draws)
    engine->Tree()->DeleteNode( particle );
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

    int new_waver_flag;

    temp_pos_x = pos_x;
    temp_pos_y = pos_y;
    temp_head_theta = head_theta;

    //    cout << "calling update " << endl;
    if(neighbor_sims->isEmpty())
      {
	//	cout << "neighbors empty " << endl;
	//	if (rand() <= (RAND_MAX/4))
	rand_move = true;
	neighsims = false;
	tempaffect = 0;
      }

    while(!(neighbor_sims->isEmpty()))
      {	tempsim = neighbor_sims->pop_front();

      tempdist = distance(tempsim);
      tempx = tempsim->pos_x - pos_x;
      tempy = tempsim->pos_y - pos_y;

      if(((int)tempy) != 0)
	temptheta = acos(tempx/(sqrt(tempx*tempx + tempy*tempy)))+
	  ((((int)tempy/abs((int)tempy))==-1)?M_PI:0)+ATTRACTION;
      else if((((int)tempx)!=0)&&(((int)tempx/abs((int)tempx))>0))
	temptheta = ATTRACTION;
      else
	temptheta = M_PI+ATTRACTION;
      //      cout << "temptheta = " << temptheta 
      //	   << " & rel_dis = " << tempdist << endl;

      //      cout << "distance = " << tempdist << endl << endl;
      //      cout << this << " neighbors 1" << neighbor_sims->getcount() << endl;
      if( (tempdist <= (SPRITE_WIDTH/2)) && (vel_s > (MAX_VEL/4)))
	{
	  if (acos((tempsim->vel_s*cos(tempsim->head_theta)*v_x + 
		    tempsim->vel_s*sin(tempsim->head_theta)*v_y)
			 /(sqrt(tempsim->vel_s*cos(tempsim->head_theta)*
				tempsim->vel_s*cos(tempsim->head_theta)+
				tempsim->vel_s*sin(tempsim->head_theta)*
				tempsim->vel_s*sin(tempsim->head_theta))
			   *sqrt(v_x*v_x+v_y*v_y))) > (M_PI/8)) {
	    vel_s *= SPRITE_WIDTH/(2*SPRITE_WIDTH-tempdist);
	    temp_head_theta = tempsim->head_theta;

	    temp_pos_x += MAX_VEL * cos(temp_head_theta);
	    temp_pos_y += MAX_VEL * sin(temp_head_theta);
	  }
	  else
	    temp_head_theta *= 2;

	  if ((tempsim->it_flag) && (!it_flag)){
	    set_it(true);
	    tempsim->set_it(false);
	  } else if (it_flag && (!tempsim->it_flag)){
	    set_it(false);
	    tempsim->set_it(true);
	  }
	}
      
      //      cout << "(" <<(int) pos_x << ", " <<(int) pos_y << ") + (";

      if((((int)tempx) != 0)&&(abs((int)tempdist)<(SIGHT_RADIUS-1)))
	affect_x += ATTRACT_MAGNITUDE*cos(temptheta+2*M_PI)*
	  log10(SIGHT_RADIUS-abs((int)tempdist))/log10(SIGHT_RADIUS);

      //      cout << (int) affect_x << ", ";

      if((((int)tempy) != 0)&&(abs((int)tempdist)<(SIGHT_RADIUS-1)))
	affect_y += ATTRACT_MAGNITUDE*sin(temptheta+2*M_PI)*
	  log10(SIGHT_RADIUS-abs((int)tempdist))/log10(SIGHT_RADIUS);

      //      cout << (int) affect_y << ") to (" << tempsim->pos_x << ", "
      //	   << tempsim->pos_y << ")" << endl;

      /*
	tempaffect = pos_x-tempdist*tempsim->pos_x;
	if ((abs((int)tempaffect) > 0) && (abs((int)tempaffect)<(SIGHT_RADIUS-1)))
	  affect_x += (ATTRACTION*log10(SIGHT_RADIUS-abs((int) tempaffect))/
		       log10((int)SIGHT_RADIUS))*
	    (((int)tempaffect/abs((int)tempaffect)));

	tempaffect = pos_y-tempsim->pos_y;

	if ((abs((int)tempaffect) > 0) && (abs((int)tempaffect)<(SIGHT_RADIUS-1))) {
	  affect_y += (-1*ATTRACTION*log10(SIGHT_RADIUS-abs((int) tempaffect))/
		       log10((int) SIGHT_RADIUS))*
	    ((int) tempaffect/abs((int)tempaffect));
      
	}
      */
      }

    if (neighsims)
      {
	// overloading tempx to mean the new desired x heading
	
	//	affect_x += (rand() % 2 - 1);

	// ditto tempy
	
	//	affect_y += (rand() % 2 - 1);
	
	if (!((v_x == 0 && v_y == 0) || (affect_x == 0 && affect_y == 0)))
	temptheta = acos((affect_x*v_x + affect_y*v_y)
			 /(sqrt(v_x*v_x+v_y*v_y)
			   *sqrt(affect_x*affect_x+affect_y*affect_y)));
	else
	  temptheta = 0;

	if (abs(affect_x) > (4*ATTRACT_MAGNITUDE/5))
	  vel_s -= ACCELERATION / 2 * cos(temp_head_theta);
	if (abs(affect_y) > (4*ATTRACT_MAGNITUDE/5))
	  vel_s -= ACCELERATION / 2 * sin(temp_head_theta);

      }

    if (rand_move)
      {
	affect_x = (rand() % 60 - 30);
	affect_y = (rand() % 60 - 30);
	
	if (!((v_x == 0 && v_y == 0) || (affect_x == 0 && affect_y == 0)))
	  temptheta = acos((affect_x*v_x + affect_y*v_y)
			   /(sqrt(v_x*v_x+v_y*v_y)
			     *sqrt(affect_x*affect_x+affect_y*affect_y)));
	else
	  temptheta = 0;
      }

    if ((vel_s < MAX_VEL)&&(temptheta < (3*M_PI/4)))
      vel_s += ACCELERATION;
    else
      vel_s -= ACCELERATION;
    
    if (vel_s > MAX_VEL)
      vel_s -= ACCELERATION/3;     
 

    //    cout << "temptheta = " << (int)((temptheta / M_PI) * 180) 
    //	 << "& y' = " << affect_x*v_y+affect_y*v_x << endl;

    if (temptheta > 0.2)
      temptheta = 0.2;

    new_waver_flag = (affect_x*v_y+affect_y*v_x>=0)?1:-1;

    if(new_waver_flag != waver_flag)
      waver++;
    else
      waver = 0;

    if (waver == 4) {
      new_waver_flag = waver_flag;
      waver = 0;
    }

    waver_flag = new_waver_flag;

    if (new_waver_flag >= 0)
      temp_head_theta += temptheta;
    else
      temp_head_theta -= temptheta;
    
    if (vel_s < MAX_VEL)
      vel_s += ACCELERATION;
    
    if (vel_s > MAX_VEL)
      vel_s -= ACCELERATION/3;
    
    temp_pos_x += vel_s * cos(temp_head_theta);
    temp_pos_y += vel_s * sin(temp_head_theta);
    
    return;

  }

void Sim::finalize_update() {
  pos_x = temp_pos_x;
  pos_y = temp_pos_y;
  head_theta = temp_head_theta;
  it_flag = temp_it_flag;

  if (pos_x < 0) {
    pos_x = abs(pos_x);
    head_theta = -(head_theta+M_PI);
  }
  else if (pos_x > SCREEN_SIZE_X ) {
    pos_x = SCREEN_SIZE_X*2 - pos_x;
    head_theta = -(head_theta+M_PI);
    }
  if (pos_y < 0) {
    pos_y = abs(pos_y);
    head_theta = -head_theta;
  }
  else if (pos_y > SCREEN_SIZE_Y ) {
    pos_y = SCREEN_SIZE_Y*2 - pos_y;
    head_theta = -head_theta;
  }

  if(draws) {

    if((flash==1) || (flash>=5)) {
      KrColorTransform color;

      color.SetRed( colorR, 0 );
      color.SetGreen( colorG, 0 );
      color.SetBlue( colorB, 0 );

      particle->SetColor( color );
      if (flash==1)
	flash = 0;
      else {
	flash++;
	if (flash > 7)
	  flash = 2;
      }
    }
    if((flash>=2)&&(flash<5)) {
      particle->SetColor( white );
      flash++;
    }

    particle->SetPos( (int) pos_x, (int) pos_y );
    shadow->SetPos( (int) (pos_x - (SHADOW_DISTANCE * cos(head_theta))),
		    (int) (pos_y - (SHADOW_DISTANCE * sin(head_theta))) );
  }
  return;
}



SimLink::SimLink(void) {
  sim = NULL; next = NULL; simcount=0; 
} 

 bool SimLink::isEmpty(void) {
   return (sim == NULL);
 }

 void SimLink::push_back(Sim* sim_) {
   SimLink* trav;
   trav = this;
   while(trav->sim != NULL)
     trav = trav->next;

   trav->sim = sim_;

   trav->next = new SimLink();

   simcount++;
 }


 Sim* SimLink::front(void) {

   return sim;

 }

Sim* SimLink::pop_front(void) {

   if (!isEmpty()) {

     simcount--;

     Sim* tempsim;
     SimLink* trav;
     trav = this;
     
     while(trav->next->next != NULL)
       trav = trav->next;

     tempsim = trav->sim;
     trav->sim = NULL;
     delete trav->next;
     trav->next = NULL;

     return tempsim;

   } else {

     return NULL;
     
   }
 }
