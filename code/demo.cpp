/*
  Demo game using Kyra sprite library and SDL
  by Max Robinson
  copyright 2002
  All rights reserved
*/

#include <iostream.h>

#include "SDL.h"
#include <stdlib.h>
#include <math.h>  // MHR added for cos() sin() functions
#include "/usr/local/include/Kyra/engine/kyra.h"
#include "sim.hh"
#include "globdefs.h"

// Include the automatically generated header by the graphics tool
#include "demo.h"


#define SDL_TIMER_EVENT ( SDL_USEREVENT + 0 )
const int TIMER_INTERVAL = 80;

const int SCREENX = 640;
const int SCREENY = 480;
const int BOUNDING_BOX = 150;
//const double SHADOW_DISTANCE = 4.0;

// MHR
const int SPEED = 3; // No. of pixels each particle moves


// A structure to store a sim's data.  Should really be a class, but that's
// already been done by Shane.  For the sake of a quick demo, here's a struct
struct Player
{
  KrSprite* particle;
  KrSprite* shadow;
  double angle; // angle of direction in radians
  double angularSpeed; // positive or negative value in radians / game move
  double forwardSpeed; // forward speed in pixels / game move

  // floating point values, only round to ints for screen display
  double x;
  double y;
  double xAdj;
  double yAdj;
  double xShadowAdj;
  double yShadowAdj;

  bool it_flag;
};


Uint32 TimerCallback(Uint32 interval)
{
  SDL_Event event;
  event.type = SDL_TIMER_EVENT;

  SDL_PeepEvents( &event, 1, SDL_ADDEVENT, 0 );
  return TIMER_INTERVAL;
}

void createSims(KrSpriteResource* particleRes, 
		KrEngine* engine, 
		Sim** sims,
		int numsims)
{
  GlRandom random;
  double x;
  double y;
  double theta; 
  int r; 
  int g;
  int b;
  
  for (int i=0; i<numsims; i++)
    {
      /*
      int x, y;
      Sim sim;

      // The offsets are measured in pixels, and 
      // measured in the source tga file.
      x = random.Rand(SCREENX);	
      y = random.Rand(SCREENY);

      // Create the sim
      sim.x = (double) x;
      sim.y = (double) y;
      sim.angle = (double) random.Rand(256) * 2.0 * 3.14159 
	/ 256.0;
      sim.particle = new KrSprite( particleRes );
      sim.particle->SetPos( x, y );

      engine->Tree()->AddNode( 0, sim.particle );

      // Transform the color
      KrColorTransform colorXForm;

      // This takes the 3 color components, and scales
      // them back by a random percentage. This essentially
      // turns the white ball into a random color in
      // RGB space.
      colorXForm.SetRed( random.Rand( 256 ), 0 );
      colorXForm.SetGreen( random.Rand( 256 ), 0 );
      colorXForm.SetBlue( random.Rand( 256 ), 0 );

      sim.particle->SetColor( colorXForm );
      */
      
      x = (double) random.Rand( SCREEN_SIZE_X );
      y = (double) random.Rand( SCREEN_SIZE_Y );
      theta = (double) random.Rand( MAX_RGB_VALUE ) * 2 * M_PI / MAX_RGB_VALUE;
      r = random.Rand( MAX_RGB_VALUE ) + 10;
      g = random.Rand( MAX_RGB_VALUE ) + 10;
      b = random.Rand( MAX_RGB_VALUE ) + 10;
      Sim* sim = new Sim( x, 
			  y,
			  theta,
			  0,
			  false,
			  r,
			  g,
			  b,
			  particleRes,
			  engine,
			  true);
      sims[i] = sim;
      
    }
}

void createPlayer(KrSpriteResource* particleRes, 
		  KrEngine* engine,
		  Player* player)
{
  int x, y;

  // The offsets are measured in pixels, and 
  // measured in the source tga file.
  x = SCREEN_SIZE_X / 2;	
  y = SCREEN_SIZE_Y / 2;

  // Create the sim
  player->x = (double) x;
  player->y = (double) y;
  player->angle = 0.0;
  player->it_flag = true;
  player->angularSpeed = 0.0;
  player->forwardSpeed = 0.0;
  player->particle = new KrSprite( particleRes );
  player->shadow = new KrSprite( particleRes );
  player->particle->SetPos( x, y );
  player->shadow->SetPos(x-(int)SHADOW_DISTANCE, y-(int)SHADOW_DISTANCE);

  engine->Tree()->AddNode( 0, player->particle );
  engine->Tree()->AddNode( 0, player->shadow );

  // Transform the color
  KrColorTransform colorXForm;

  // Make the player blue colored
  colorXForm.SetRed( 0, 0 );
  colorXForm.SetGreen( 0, 0 );
  colorXForm.SetBlue( 255, 0 );

  player->particle->SetColor( colorXForm );

  // Transform the color
  KrColorTransform black;

  // Make the player blue colored
  black.SetRed( 0, 0 );
  black.SetGreen( 0, 0 );
  black.SetBlue( 0, 0 );

  player->shadow->SetColor( black );
}

int main( int argc, char *argv[] )
{
  // Our single keyboard-controlled player in this example
  Player player;

  // linked list for our spell effects.

  // A random number generator.
  GlRandom random;

  int numsims;

  if (argc != 2) {
    return -1;
  }
  else {
    numsims = atoi(argv[1]);
    cout << numsims << " " << M_PI/6 << endl;
  }

  srand( time ( NULL ) );

  bool coast = false;
  bool speedup = false;
  bool slowdown = false;
  bool it_flag = true;
  bool change_it_flag = false;
  bool a_key = true;


  SDL_Surface* screen;

  const SDL_version* sdlVersion = SDL_Linked_Version();
  if ( sdlVersion->minor < 2 )
    {
      printf( "SDL version must be at least 1.2.0" );
      exit( 254 );
    }

  /* Initialize the SDL library */
  if ( SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER|SDL_INIT_NOPARACHUTE) < 0 ) {
    printf( "Couldn't initialize SDL: %s\n",SDL_GetError());
    exit(255);
  }

  /* Create a display for the image */
  screen = SDL_SetVideoMode( SCREEN_SIZE_X, SCREEN_SIZE_Y, 0, SDL_SWSURFACE );
  if ( screen == NULL ) {
    exit(3);
  }

  KrEngine* engine = new KrEngine( screen );
  engine->Draw();

  // Load the dat file.
  // The dat file was carefully created in the sprite
  // editor. Loading allows us access to the 
  // MAGE, PARTICLE, and CARPET.
  if ( !engine->Vault()->LoadDatFile( "demo.dat" ) )
    {
      printf( "Error loading the tutorial dat file\n" );
      exit( 255 );
    }

  // Get the Particle resource
  KrSpriteResource* particleRes = engine->Vault()->GetSpriteResource( TUT1_PARTICLE );
  GLASSERT( particleRes );

  KrRGBA gray, grayAlpha;
  gray.Set( 128, 128, 128 );
  grayAlpha.Set( 128, 128, 128, 128 );

  Sim** sims;
  sims = new Sim*[numsims];

  int v_x, v_y;

  KrBoxResource* boxRes;
  boxRes = new KrBoxResource( "", BOUNDING_BOX, BOUNDING_BOX, &gray, 1, 0);
  engine->Vault()->AddResource(boxRes);

  KrBox *box = new KrBox(boxRes);
  engine->Tree()->AddNode( 0, box);

  createPlayer(particleRes, engine, &player);
  createSims(particleRes, engine, sims, numsims);

  SDL_Event event;
  bool done = false;

  // Start timing!
  SDL_SetTimer( TIMER_INTERVAL, TimerCallback );

  while( !done && SDL_WaitEvent(&event) )
    {
      if ( event.type == SDL_QUIT )
	break;

      switch(event.type)
	{
	case SDL_KEYDOWN:
	  {
	    // Check the SDLKey values and change player's rotational speed
	    switch (event.key.keysym.sym)
	      {
	      case SDLK_LEFT:
		player.angularSpeed = -0.2;
		break;
	      case SDLK_RIGHT:
		player.angularSpeed = 0.2;
		break;
	      case SDLK_UP:
		speedup = true;
		slowdown = false;
		coast = false;
		break;
	      case SDLK_DOWN:
		speedup = false;
		slowdown = true;
		coast = false;
		break;
	      case SDLK_q:
		done = true;
		break;
	      case SDLK_a:
		a_key = false;
		break;

	      default:
		break;
	      }
	  }
	  break;

	case SDL_KEYUP:
	  {
	    switch (event.key.keysym.sym)
	      {
	      case SDLK_LEFT:
		if (player.angularSpeed < 0)
		  player.angularSpeed = 0;
		break;
	      case SDLK_RIGHT:
		if (player.angularSpeed > 0)
		  player.angularSpeed = 0;
		break;
	      case SDLK_UP:
	        coast = true;
		speedup = false;
		slowdown = false;
		break;
	      case SDLK_DOWN:
		coast = true;
		speedup = false;
		slowdown = false;
		break;
	      case SDLK_a:
		a_key = true;
	      default:
		break;
	      }
	  }
	  break;

	case SDL_TIMER_EVENT:
	  {
	    // Make a dummy sim with player's position
	    Sim playerSim(player.x, player.y, player.angle,
			  player.forwardSpeed, it_flag,
			  0, 0, 0, particleRes, engine, false);

	    v_x = player.forwardSpeed * cos(player.angle);
	    v_y = player.forwardSpeed * sin(player.angle);

	    // checking for neighbors
	    if(a_key)
	    for(int j=0; j<numsims; j++) {
	      if (playerSim.distance(sims[j])<SIGHT_RADIUS) {
		  sims[j]->add_neighbor(&playerSim);

		  if( (playerSim.distance(sims[j]) <= (SPRITE_WIDTH/2)) 
		      && (player.forwardSpeed > (MAX_VEL/4)))
		    {
		      if (acos((sims[j]->get_vel_s()*
				cos(sims[j]->get_head_theta())*
				v_x 
				+sims[j]->get_vel_s()*
				sin(sims[j]->get_head_theta())*
				v_y)
			       /(sqrt(sims[j]->get_vel_s()*
				      cos(sims[j]->get_head_theta())*
				      sims[j]->get_vel_s()*
				      cos(sims[j]->get_head_theta())
				      +sims[j]->get_vel_s()*
				      sin(sims[j]->get_head_theta())*
				      sims[j]->get_vel_s()*
				      sin(sims[j]->get_head_theta()))
				 *sqrt(v_x*v_x+v_y*v_y))) > (M_PI/8)) {
			player.forwardSpeed *= SPRITE_WIDTH/
			  (2*SPRITE_WIDTH-playerSim.distance(sims[j]));
			player.angle = sims[j]->get_head_theta();
			
			player.x += MAX_VEL * cos(player.angle);
			player.y += MAX_VEL * sin(player.angle);
		      }
		      else
			player.angle *= 2;
		    }
	      }
	      for(int k=(numsims-1); k>j; k--)
		if (sims[k]->distance(sims[j])<SIGHT_RADIUS) {
		  sims[k]->add_neighbor(sims[j]);
		  sims[j]->add_neighbor(sims[k]);
		}
	      
	    }
		
	    if(coast) {
	      player.forwardSpeed -= ACCELERATION/3;
	      if (player.forwardSpeed<0) {
		player.forwardSpeed = 0;
		coast = false;
	      }
	    } else if(speedup) {
	      if(player.forwardSpeed < MAX_VEL)
		player.forwardSpeed += ACCELERATION;
	      if (player.forwardSpeed > MAX_VEL) 
		player.forwardSpeed = MAX_VEL;
	    } else if(slowdown) {
	      player.forwardSpeed -= ACCELERATION;
	      if (player.forwardSpeed <= 0) {
		player.forwardSpeed = 0;
		slowdown = false;
	      }
	    } else {
	      if (player.forwardSpeed > MAX_VEL) {
		player.forwardSpeed -= ACCELERATION/3;
	      }
	    }

	    // Update the player's position
	    player.angle += player.angularSpeed;
	    player.xAdj = cos(player.angle) * player.forwardSpeed;
	    player.yAdj = sin(player.angle) * player.forwardSpeed;
	    player.xShadowAdj = cos(player.angle) * SHADOW_DISTANCE;
	    player.yShadowAdj = sin(player.angle) * SHADOW_DISTANCE;
	    player.x = player.x + player.xAdj;
	    player.y = player.y + player.yAdj;

	    if (player.x < 0) {
	      player.x = abs(player.x);
	      player.angle = -(player.angle+M_PI);
	    }
	    else if (player.x > SCREEN_SIZE_X ) {
	      player.x = SCREEN_SIZE_X*2 - player.x;
	      player.angle = -(player.angle+M_PI);
	    }
	    if (player.y < 0) {
	      player.y = abs(player.y);
	      player.angle = -(player.angle);
	    }
	    else if (player.y > SCREEN_SIZE_Y ) {
	      player.y = SCREEN_SIZE_Y*2 - player.y;
	      player.angle = -player.angle;
	    }

	    /*
	    if (player.x < 0)
	      player.x = 0;
	    if (player.y < 0)
	      player.y = 0;
	    if (player.x > SCREEN_SIZE_X)
	      player.x = SCREEN_SIZE_X;
	    if (player.y > SCREEN_SIZE_Y)
	      player.y = SCREEN_SIZE_Y;
	    */
	      
	    player.particle->SetPos( (int) player.x, (int) player.y);
	    player.shadow->SetPos( (int) (player.x - player.xShadowAdj),
				   (int) (player.y - player.yShadowAdj));

	    // Make the bounding box follow the player
	    int boxAdj = BOUNDING_BOX / 2;
	    box->SetPos( (int) player.x - boxAdj, (int) player.y - boxAdj);

	    // Walk the list and move the particles
	    //	    GlCircleListIterator< Sim > it( sims );
	    //	    for( it.Begin(); !it.Done(); it.Next() )
	    for (int j=0; j<numsims; j++)
	      {
		/*
		KrSprite* particle = it.Current().particle;

		// This particle stays on the stage. So
		// move it based on speed.
		// turn left or right
		double turnFactor;
		if (random.Rand(2) == 0)
		  turnFactor = 1.0;
		else
		  turnFactor = -1.0;

		it.Current().angle = it.Current().angle + 
		  turnFactor * 0.2;
		it.Current().xAdj = cos(it.Current().angle) * SPEED;
		it.Current().yAdj = sin(it.Current().angle) * SPEED;
		it.Current().x = it.Current().x + it.Current().xAdj;
		it.Current().y = it.Current().y + it.Current().yAdj;
		if (it.Current().x < 0)
		  it.Current().x = 0;
		if (it.Current().y < 0)
		  it.Current().y = 0;
		if (it.Current().x > SCREENX)
		  it.Current().x = SCREENX;
		if (it.Current().y > SCREENY)
		  it.Current().y = SCREENY;
		particle->SetPos( (int) it.Current().x,
				  (int) it.Current().y );
		*/
		sims[j]->update();
	      }

	    for (int j=0; j<numsims; j++)
	      {

		sims[j]->finalize_update();
	      }

	    playerSim.finalize_update();
	    player.it_flag = playerSim.is_it();
	    it_flag = player.it_flag;

	    engine->Draw();
	  }
	  break;

	default:
	  break;
	}

    }

  delete engine;

  SDL_Quit();	
  return 0;
}

