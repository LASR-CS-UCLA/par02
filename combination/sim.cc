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

	color.SetRed( 255 , 0 );
	color.SetGreen( 105, 0 );
	color.SetBlue( 180, 0 );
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
    chaseR = 0;
    chaseG = 0;
    chaseB = 0;
    chasedist = 600;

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
    chaseR = 0;
    chaseG = 0;
    chaseB = 0;
    chasedist = 600;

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
    chaseR = 0;
    chaseG = 0;
    chaseB = 0;
    chasedist = 600;
  }

Sim::~Sim()
  {
    if (draws) {
      particle->SetColor( white );
      engine->Tree()->DeleteNode( particle );
      engine->Tree()->DeleteNode( shadow );
    }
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
    double temptheta2 = 0;

    double tempt1, tempt2;
    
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

    while(!(neighbor_sims->isEmpty())){	

      tempsim = neighbor_sims->pop_front();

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
      
      /*
      if(temptheta > 2*M_PI)
	temptheta -= 2*M_PI;
      else if(temptheta < 0)
	temptheta += 2*M_PI;
      */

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
      
      if(!it_flag){
	
	//	cout << 0 << " ";

	if((((int)tempx) != 0)&&(abs((int)tempdist)<(SIGHT_RADIUS-1)))
	  affect_x += ATTRACT_MAGNITUDE*cos(temptheta)*
	    log10(SIGHT_RADIUS-abs((int)tempdist))/log10(SIGHT_RADIUS);
	
	//      cout << (int) affect_x << ", ";
	
	if((((int)tempy) != 0)&&(abs((int)tempdist)<(SIGHT_RADIUS-1)))
	  affect_y += ATTRACT_MAGNITUDE*sin(temptheta)*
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
      } else {

	//	cout << 1 << " ";

	if (chaseR == 0) {
	  chaseR = tempsim->colorR;
	  chaseG = tempsim->colorG;
	  chaseB = tempsim->colorB;
	}

	if((chaseR != tempsim->colorR) ||
	   (chaseG != tempsim->colorG) ||
	   (chaseB != tempsim->colorB)) {
	  int tempt = ((int)(tempx*v_y + tempy*v_x))/
	    abs((int)(tempx*v_y + tempy*v_x));
	  
	  tempt = (int)head_theta;
	  tempt += ((tempt == 1)?(int)temptheta:-(int)temptheta);
	  if (tempt > 2*M_PI)
	    tempt = tempt - (int)(2*M_PI);
	  else if (tempt < 0)
	    tempt = tempt + (int)(2*M_PI);
	  
	  if (tempdist < chasedist)
	    if ((tempt < M_PI/8) || (tempt > (15*M_PI/8))) {
	      chaseR = tempsim->colorR;
	      chaseG = tempsim->colorG;
	      chaseB = tempsim->colorB;
	      chasedist = tempdist;
	    }
	} else {
	  affect_x = ATTRACT_MAGNITUDE*cos(temptheta);
	  affect_y = ATTRACT_MAGNITUDE*sin(temptheta);
	}
      }      

    }

    if (neighsims)
      {
	// overloading tempx to mean the new desired x heading
	
	affect_x += (rand() % 3 - 1);

	// ditto tempy
	
	affect_y += (rand() % 3 - 1);
	
	if (!((v_x == 0 && v_y == 0) || (affect_x == 0 && affect_y == 0)))
	temptheta = acos((affect_x*v_x + affect_y*v_y)
			 /(sqrt(v_x*v_x+v_y*v_y)
			   *sqrt(affect_x*affect_x+affect_y*affect_y)));
	else
	  temptheta = 0;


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
    
    if (vel_s > MAX_VEL)
      vel_s -= ACCELERATION/3;     
 

    //    cout << "temptheta = " << (int)((temptheta / M_PI) * 180) 
    //	 << "& y' = " << affect_x*v_y+affect_y*v_x << endl;

        /*
    if (temptheta > 0.2)
      temptheta = 0.2;
        */


    ///*
    if (temptheta > 0.2)
      temptheta2 = 0.2;
    else
      temptheta2 = temptheta;
    //*/


    new_waver_flag = (affect_x*v_y+affect_y*v_x>=0)?1:-1;

    /*
    cout << "v = (" << v_x << ", " << v_y << ") affect = ("
	 << affect_x << ", " << affect_y << ")" 
	 << " makes " << new_waver_flag << endl;
    */

    //    /*

    if(new_waver_flag != waver_flag)
      waver++;
    else
      waver = 0;
    
    if(waver == 2) {
      waver = -2;
    }
    else if (waver < 0) {
      new_waver_flag = waver_flag;
      waver++;
    }
    
    waver_flag = new_waver_flag;
    //    */    

    ///*
    tempt1 = temp_head_theta + temptheta2;
    if (tempt1 > (2*M_PI))
      tempt1 -= 2*M_PI;
    if(abs((int)(tempt1*180/M_PI)-(int)(temptheta*180/M_PI)) >
       abs((int)((tempt1-2*M_PI)*180/M_PI)-(int)(temptheta*180/M_PI)))
      tempt1 -= 2*M_PI;

    
    tempt2 = temp_head_theta - temptheta2;
    if (tempt2 < 0)
      tempt2 += 2*M_PI;
    if(abs((int)(tempt2*180/M_PI)-(int)(temptheta*180/M_PI)) >
       abs((int)((tempt2-2*M_PI)*180/M_PI)-(int)(temptheta*180/M_PI)))
      tempt2 -= 2*M_PI;

    /*
    cout << "temptheta = " << new_waver_flag*temptheta
	 << " tempt1 = " << tempt1 << " & tempt2 = " << tempt2 << endl;

    if(new_waver_flag < 0)
      if (abs((int)(tempt1-(2*M_PI-temptheta)))<
	  abs((int)(tempt2-(2*M_PI-temptheta))))
	{
	temp_head_theta = tempt1 - temptheta2;
	cout << "tempt1" << endl;
	}
      else{
	cout << "tempt2" << endl;
	temp_head_theta = tempt2 + temptheta2;
      }
    else
      if (abs((int)(tempt1-temptheta))<
	  abs((int)(tempt2-temptheta)))
	{
	temp_head_theta = tempt1 - temptheta2;
	cout << "tempt1" << endl;
	}
      else{
	cout << "tempt2" << endl;
	temp_head_theta = tempt2 + temptheta2;
      }
    */
    ///*
    if((((tempt1-temptheta)<(M_PI/8))&&((temptheta-tempt2)<(M_PI/8))) ||
       (((temptheta-tempt1)<(M_PI/8))&&((tempt2-temptheta)<(M_PI/8))))
      temp_head_theta = tempt1;
    else if (new_waver_flag >= 0)
      temp_head_theta += temptheta2;
    else
      temp_head_theta -= temptheta2;
    //*/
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
  if(head_theta > (2*M_PI))
    head_theta -= 2*M_PI;
  else if(head_theta < 0)
    head_theta += 2*M_PI;
  it_flag = temp_it_flag;

  if (pos_x < 0) {
    pos_x = fabs(pos_x);
    head_theta = -(head_theta+M_PI);
  }
  else if (pos_x > SCREEN_SIZE_X ) {
    pos_x = SCREEN_SIZE_X*2 - pos_x;
    head_theta = -(head_theta+M_PI);
    }
  if (pos_y < 0) {
    pos_y = fabs(pos_y);
    head_theta = -head_theta;
  }
  else if (pos_y > SCREEN_SIZE_Y ) {
    pos_y = SCREEN_SIZE_Y*2 - pos_y;
    head_theta = -head_theta;
  }

  if(draws) {

    cout << "drawing sim" << endl;
	cout << colorR << ":" << colorG << ":" << colorB << "\n";
	
    if(flash==1)
      flash = 0;

    if(flash>=5) {
      KrColorTransform color;

      color.SetRed( colorR, 0 );
      color.SetGreen( colorG, 0 );
      color.SetBlue( colorB, 0 );

      particle->SetColor( color );
      flash++;
      if (flash > 7)
	flash = 2;
    
    }
    if((flash>=2)&&(flash<5)) {
      particle->SetColor( white );
      flash++;
    }

	cout << "Going to return from DRAW\n";
    particle->SetPos( (int) pos_x, (int) pos_y );
    shadow->SetPos( (int) (pos_x - (SHADOW_DISTANCE * cos(head_theta))),
		    (int) (pos_y - (SHADOW_DISTANCE * sin(head_theta))) );
  }
  cout << "Returning from DRAW\n";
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
