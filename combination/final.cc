/*
  Demo game using Kyra sprite library and SDL
  by Max Robinson
  copyright 2002
  All rights reserved
*/

#include <iostream.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include "SDL.h"
#include <stdlib.h>
#include <math.h>  // MHR added for cos() sin() functions
#include "/usr/local/include/Kyra/engine/kyra.h"
#include "sim.hh"
#include "globdefs.h"

// Include the automatically generated header by the graphics tool
#include "demo.h"

#include "mpi.h"

#define MAX_ROUNDS 300
#define METRIC_FOR_LOAD_BALANCING 2

/* Metric for deciding what algorithm to use for load balancing
 * 1 -- Proximity Metric
 * 2 -- Bounding Box
 */

#define CENTRALIZED 0
/* Metric for choosing centralized load balancing
 * 0 -- Fully decentralized
 * 1 -- Centralized; one of the players knows everything
 */

typedef struct
{
	double pos_x;
	double pos_y;
	double head_theta;
	double vel_s;
	char it_flag;
	int colorR;
	int colorG;
	int colorB;
} my_sim;

struct bounding_box
{
	double x1,y1;	/*** x1 < x2 ;; y1 < y2 ***/
	double x2,y2;
};

// Dummy functions
void calc_sim()
{
	return;
}

double calc_player_pos_x()
{
	return 0.0;
}

double calc_player_pos_y()
{
	return 0.0;
}
// End of dummy functions

void regulate(struct bounding_box *b)
{
	double temp;
	
	if(b->x1 > b->x2)
	{
		temp = b->x2;
		b->x2 = b->x1;
		b->x1 = temp;
	}
	if(b->y1 > b->y2)
	{
		temp = b->y2;
		b->y2 = b->y1;
		b->y1 = temp;
	}
	return;
}

void make_bounding_box(struct bounding_box *b,double *arr)
{
	b->x1=arr[0];
	b->y1=arr[1];
	b->x2=arr[2];
	b->y2=arr[3];
	regulate(b);
	return;
}

int overlap(struct bounding_box b1,struct bounding_box b2)
{
	int flag=0;
	
	/*  Check for intersection on the x-axis */
	
	if(b2.x1 > b1.x2 || b1.x1 > b2.x2)
		flag=0;
	else
		flag=1;

	/* If no x-intersection, return false */
	
	if(flag == 0)
		return 0;
	
	/* Check intersection on y-axis */
	
	if(b2.y1 > b1.y2 || b1.y1 > b2.y2)
		return 0;
	else
		return 1;
}

int present(double x,double y,struct bounding_box b)
{

	/*** Return value 0 = outside the box
	 *   Return value 1 = completely inside the box
	 *   Return value 2 = owned by box but shared with another
	***/	
	 
	struct bounding_box b_local = b;

	regulate(&b_local);

	if(x >= b_local.x1 && x <= b_local.x2 && y >= b_local.y1 && y <= b_local.y2)
	{
		if(x == b_local.x1 || x == b_local.x2)
			return 2;
		if(y == b_local.y1 || y == b_local.y2)
			return 2;
		return 1;
	}
	else
		return 0;
}

struct bounding_box intersection(struct bounding_box b1,struct bounding_box b2)
{
	struct bounding_box b;
	struct bounding_box b1_local;
	struct bounding_box b2_local;

	b1_local = b1;
	b2_local = b2;
	
	regulate(&b1_local);
	regulate(&b2_local);
	
	if(!overlap(b1_local,b2_local))
	{
		b.x1 = -1.0;
		b.y1 = -1.0;
		b.x2 = -1.0;
		b.y2 = -1.0;
		return b;
	}
	
	if(b1_local.x1 > b2_local.x1)
		b.x1 = b1_local.x1;
	else
		b.x1 = b2_local.x1;

	if(b1_local.x2 > b2_local.x2)
		b.x2 = b2_local.x2;
	else
		b.x2 = b1_local.x2;

	if(b1_local.y1 > b2_local.y1)
		b.y1 = b1_local.y1;
	else
		b.y1 = b2_local.y1;

	if(b1_local.y2 > b2_local.y2)
		b.y2 = b2_local.y2;
	else
		b.y2 = b1_local.y2;
		
	return b;
}

double find_distance(double x1,double y1,double x2,double y2)
{
	return sqrt((x1-x2)*(x1-x2) + (y1-y2)*(y1-y2));
}

void sort_descending(double *dist,Sim **sarray,int n)
{
	int i,j;
	double temp;
	Sim *stemp;

	for(i=0;i<n-1;i++)
	{
		for(j=0;j<n-i-1;j++)
		{
			if(dist[j] < dist[j+1])
			{
				temp = dist[j];
				stemp = sarray[j];
				dist[j] = dist[j+1];
				sarray[j] = sarray[j+1];
				dist[j+1] = temp;
				sarray[j+1] = stemp;
			}
		}
	}
	
	return;
}

int find_nearest_player(double x,double y,int me,double *px,double *py,int n)
{
	int i,index=me;
	int flag=0;
	double d,min=0;
	
	for(i=0;i<n;i++)
	{
		if(i==me)
			continue;
		d=find_distance(x,y,px[i],py[i]);
		if(flag==0)
		{
			min=d;
			index=i;
			flag=1;
		}
		if(d<min)
		{
			min=d;
			index=i;
		}
	}
	return index;
}

int count(int *target,int num,int id)
{
	int i,counter=0;
	for(i=0;i<num;i++)
		if(target[i]==id)
			counter++;
	return counter;
}

int not_increases(double x,double y,Sim **sarr,int n)
{
	int i;
	double maxx=0,maxy=0;
	double assx=0,assy=0;
	double minx=0,miny=0;
	double asnx=0,asny=0;
	struct bounding_box b;
	
	for(i=0;i<n;i++)
	{
		if(i==0)
		{
			minx=sarr[0]->get_x();
			miny=sarr[0]->get_y();
			asnx=miny;
			asny=minx;
		}
		if(sarr[i]->get_x() > maxx)
		{
			maxx=sarr[i]->get_x();
			assy=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() > maxy)
		{
			maxy=sarr[i]->get_y();
			assx=sarr[i]->get_x();
		}
		if(sarr[i]->get_x() < minx)
		{
			minx=sarr[i]->get_x();
			asny=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() < miny)
		{
			miny=sarr[i]->get_y();
			asnx=sarr[i]->get_x();
		}
	}
	b.x1=(minx-SIGHT_RADIUS < 0? 0:minx-SIGHT_RADIUS);
	b.y1=(miny-SIGHT_RADIUS < 0? 0:miny-SIGHT_RADIUS);
	b.x2=(maxx+SIGHT_RADIUS > SCREEN_SIZE_X? SCREEN_SIZE_X:maxx+SIGHT_RADIUS);
	b.y2=(maxy+SIGHT_RADIUS > SCREEN_SIZE_Y? SCREEN_SIZE_Y:maxy+SIGHT_RADIUS);
	if(present(x,y,b)==1 || present(x,y,b)==2)
		return 1;
	else
		return 0;
}

void recompute(struct bounding_box *b,Sim **sarr,int n)
{
	int i;
	double maxx=0,maxy=0;
	double assx=0,assy=0;
	double minx=0,miny=0;
	double asnx=0,asny=0;
	
	for(i=0;i<n;i++)
	{
		if(i==0)
		{
			minx=sarr[0]->get_x();
			miny=sarr[0]->get_y();
			maxx=sarr[0]->get_x();
			maxy=sarr[0]->get_y();
			asnx=miny;
			asny=minx;
		}
		if(sarr[i]->get_x() > maxx)
		{
			maxx=sarr[i]->get_x();
			assy=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() > maxy)
		{
			maxy=sarr[i]->get_y();
			assx=sarr[i]->get_x();
		}
		if(sarr[i]->get_x() < minx)
		{
			minx=sarr[i]->get_x();
			asny=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() < miny)
		{
			miny=sarr[i]->get_y();
			asnx=sarr[i]->get_x();
		}
	}
	b->x1=(minx-SIGHT_RADIUS < 0? 0:minx-SIGHT_RADIUS);
	b->y1=(miny-SIGHT_RADIUS < 0? 0:miny-SIGHT_RADIUS);
	b->x2=(maxx+SIGHT_RADIUS > SCREEN_SIZE_X? SCREEN_SIZE_X:maxx+SIGHT_RADIUS);
	b->y2=(maxy+SIGHT_RADIUS > SCREEN_SIZE_Y? SCREEN_SIZE_Y:maxy+SIGHT_RADIUS);
	return;
}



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
  //GlRandom random;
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
      
      x = (double) (rand()% SCREEN_SIZE_X);
      y = (double) (rand()% SCREEN_SIZE_Y);
      theta = ((double) (rand()% MAX_RGB_VALUE) ) * 2 * M_PI / MAX_RGB_VALUE;
      r = (rand()% MAX_RGB_VALUE ) + 10;
      g = (rand()% MAX_RGB_VALUE ) + 10;
      b = (rand()% MAX_RGB_VALUE ) + 10;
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
  x = rand() % SCREEN_SIZE_X;	
  y = rand() % SCREEN_SIZE_Y;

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

  // player->particle->SetScale( 2, 1, 0 );
  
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

  int round_counter=0;
  int curr_message_counter=0;
  int total_mesg=0;
  int mesg_byte_counter=0;
  struct timeval curr_time;
  double ctime,start_time;
 
  gettimeofday(&curr_time,(struct timezone *)0);
  start_time=(double)curr_time.tv_sec + ((double)curr_time.tv_usec)/((double)1000000);
  
  // Our single keyboard-controlled player in this example
  Player player;

  // linked list for our spell effects.

  // A random number generator.
  //GlRandom random;

  int numsims;

  /* The MPI stuff initialization */

	/**** World is a 2-dimensional continuous semi-infinite space
	 *    Each point is marked by a a coordinate pair (x,y)
	 *    x >=0 and y>=0
	 ****/
		
	int p;							/**** Number of processes ****/
	int my_rank;					/**** Rank or ID of local process ****/
	int tag=50;						/**** Unique value to identify messages ****/
	int range;						/**** Range of observation of local process 
						      			  Different from bounding box
						      			  This is an inherent capability of the player ****/
	struct bounding_box mybox;		/**** 2 coordinate pairs describing bounding box ****/
	struct bounding_box *bregions;	/**** Bounding box specs of other players ****/
	SimLink *simlist;				/**** Linked list of sims ****/
	int sim_count;					/**** Number of sims owned ****/
	int *simcount;					/**** Sim counts of all players
										  Above option needed only for centralized case ****/
	int capacity_limit = 20;			/**** Maximum number of sims that the player is able to handle ****/
	double position_x;					/**** X-coordinate of player in space ****/
	double position_y;					/**** Y-coordinate of player in space ****/
	double *positionx;					/**** X-coordinates of other players ****/
	double *positiony;					/**** Y-coordinates of other players ****/
	
	
	int i,j,k;
	double x,y;
	double *dist;
	int wait_flag;					/**** Semaphore Flag ****/
	int nsim;
	int *query;
	double my_box[4];
	double **regions;
	int *mask;						/**** Temporary scratchpad ****/
	int *target;
	int *flag;
	//char temp[]="local_box_data.";
	//char temp_str[10];
	//Sim *test_sim;
	
	my_sim mysim_sent;
	my_sim mysim_recv[500];
	int blength[8];
	MPI_Aint add[9];
	MPI_Aint disp[8];
	MPI_Datatype stype[8];
	MPI_Datatype new_sim_type;
	
	Sim **simarray;
	MPI_Status *status;
	MPI_Status stat;
	MPI_Request *req;
	MPI_Request *rep;
	
	// Just to satisfy the compiler
	range=30;
	simlist=NULL;
	simarray=(Sim **)malloc(500*sizeof(Sim *));
	// End of useless assignments
	
	MPI_Init(&argc,&argv);
	MPI_Comm_rank(MPI_COMM_WORLD,&my_rank);
	MPI_Comm_size(MPI_COMM_WORLD,&p);

	if(my_rank>=1)
		system("export DISPLAY=\"131.179.192.91:0.0\"");
	stype[0]=MPI_DOUBLE;
	stype[1]=MPI_DOUBLE;
	stype[2]=MPI_DOUBLE;
	stype[3]=MPI_DOUBLE;
	stype[4]=MPI_CHAR;
	stype[5]=MPI_INT;
	stype[6]=MPI_INT;
	stype[7]=MPI_INT;

	blength[0]=1;
	blength[1]=1;
	blength[2]=1;
	blength[3]=1;
	blength[4]=1;
	blength[5]=1;
	blength[6]=1;
	blength[7]=1;
	
	MPI_Address(&mysim_sent,&add[0]);
	MPI_Address(&(mysim_sent.pos_x),&add[1]);
	MPI_Address(&(mysim_sent.pos_y),&add[2]);
	MPI_Address(&(mysim_sent.head_theta),&add[3]);
	MPI_Address(&(mysim_sent.vel_s),&add[4]);
	MPI_Address(&(mysim_sent.it_flag),&add[5]);
	MPI_Address(&(mysim_sent.colorR),&add[6]);
	MPI_Address(&(mysim_sent.colorG),&add[7]);
	MPI_Address(&(mysim_sent.colorB),&add[8]);

	disp[0]=add[1]-add[0];
	disp[1]=add[2]-add[0];
	disp[2]=add[3]-add[0];
	disp[3]=add[4]-add[0];
	disp[4]=add[5]-add[0];
	disp[5]=add[6]-add[0];
	disp[6]=add[7]-add[0];
	disp[7]=add[8]-add[0];

	
	MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
	MPI_Type_commit(&new_sim_type);
					
	//mysim_recv=(my_sim *)malloc(p*sizeof(my_sim));
	positionx = (double *)malloc(p*sizeof(double));
	positiony = (double *)malloc(p*sizeof(double));
	mask = (int *)malloc(p*sizeof(int));
	flag = (int *)malloc(p*sizeof(int));
	query = (int *)malloc(p*sizeof(int));
	status = (MPI_Status *)malloc(p*sizeof(MPI_Status));
	req = (MPI_Request *)malloc(p*sizeof(MPI_Request));
	rep = (MPI_Request *)malloc(p*sizeof(MPI_Request));
  
	//sleep(2*my_rank);
  /*******************************/
	
  
  if (argc != 2) {
    return -1;
  }
  else {
    numsims = atoi(argv[1]);
  }

  int NUMSIMS = numsims;
  
  srand( my_rank /*time ( NULL )*/ );

  bool coast = false;
  bool speedup = false;
  bool slowdown = false;
  bool it_flag = true;
  //bool change_it_flag = false;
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

  capacity_limit=numsims;

  Sim** sims;
  sims = new Sim*[4*numsims]; // Just to make the array limits safe

  if((my_rank%2)==0)
	capacity_limit-=2;
  else 
	capacity_limit+=2;

  int v_x, v_y;

  KrBoxResource* boxRes;
  boxRes = new KrBoxResource( "", BOUNDING_BOX, BOUNDING_BOX, &gray, 1, 0);
  engine->Vault()->AddResource(boxRes);
  
  KrBox *box = new KrBox( boxRes );
  engine->Tree()->AddNode( 0, box);

  createPlayer(particleRes, engine, &player);
  createSims(particleRes, engine, sims, numsims);

  SDL_Event event;
  bool done = false;

  /* MPI stuff that initializes all players */
	
  
  	simarray=sims;
	sim_count=numsims;
  	dist = (double *)malloc(sim_count*sizeof(double));
	target = (int *)malloc(sim_count*sizeof(int));
	
	MPI_Barrier(MPI_COMM_WORLD);

	
	if(METRIC_FOR_LOAD_BALANCING == 1)
	{
		//fscanf(pt,"%s",temp_str);
		//position_x=atof(temp_str);
		//fscanf(pt,"%s",temp_str);
		//position_y=atof(temp_str);
		
		position_x=player.x;
		position_y=player.y;
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
			total_mesg+=2;
			mesg_byte_counter+=16;
		}
	}

	if(METRIC_FOR_LOAD_BALANCING == 2)
	{
		bregions=(struct bounding_box *)malloc(p*sizeof(struct bounding_box));
		regions=(double **)malloc(p*sizeof(double *));
		for(i=0;i<p;i++)
			regions[i]=(double *)malloc(4*sizeof(double));
	
		position_x=player.x;
		position_y=player.y;
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		
		/*fscanf(pt,"%s",temp_str);
		my_box[0]=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		my_box[1]=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		my_box[2]=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		my_box[3]=atof(temp_str);*/
		
		recompute(&mybox,simarray,numsims);
		
		my_box[0]=mybox.x1;
		my_box[1]=mybox.y1;
		my_box[2]=mybox.x2;
		my_box[3]=mybox.y2;
		
		//make_bounding_box(&mybox,my_box);
	
		regions[my_rank][0]=my_box[0];
		regions[my_rank][1]=my_box[1];
		regions[my_rank][2]=my_box[2];
		regions[my_rank][3]=my_box[3];
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(regions[i],4,MPI_DOUBLE,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
			total_mesg+=3;
			mesg_byte_counter+=48;
		}
		for(i=0;i<p;i++)
		{
			make_bounding_box(&bregions[i],regions[i]);
			regulate(&bregions[i]);
		}
	}
	
  /*********************************/
	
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

	    v_x = (int)(player.forwardSpeed * cos(player.angle));
	    v_y = (int)(player.forwardSpeed * sin(player.angle));

	    // checking for neighbors
	    if(a_key)
	    for(j=0; j<numsims; j++) {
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
	      player.x = fabs(player.x);
	      player.angle = -(player.angle+M_PI);
	    }
	    else if (player.x > SCREEN_SIZE_X ) {
	      player.x = SCREEN_SIZE_X*2 - player.x;
	      player.angle = -(player.angle+M_PI);
	    }
	    if (player.y < 0) {
	      player.y = fabs(player.y);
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

		int boxAdj = BOUNDING_BOX / 2;
		box->SetPos( (int) player.x - boxAdj, (int) player.y - boxAdj );

	    // Walk the list and move the particles
	    //	    GlCircleListIterator< Sim > it( sims );
	    //	    for( it.Begin(); !it.Done(); it.Next() )
	    for (j=0; j<numsims; j++)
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

	    for (j=0; j<numsims; j++)
	      {

		sims[j]->finalize_update();
	      }

	    playerSim.finalize_update();
	    player.it_flag = playerSim.is_it();
	    it_flag = player.it_flag;

		engine->Draw();
	  
	  if(METRIC_FOR_LOAD_BALANCING == 1)
	  {
		curr_message_counter=0;
		round_counter++;
			  
		/**** Lock step function -- SIM CALCULATIONS ****/
	
		/*for(i=0;i<sim_count;i++)
			simarray[i]->update();*/
		
		position_x = player.x;
		position_y = player.y;
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			curr_message_counter+=2;
			mesg_byte_counter+=16;
		}
		//if(sim_count > capacity_limit)
		if(true)
		{
			/* Calculate distance of all sims from the player
			 * and then sort them in descending order; then try
			 * to send the farthest sims to their nearest players
			 */
			for(i=0; i < sim_count; i++)
			{
				x = simarray[i]->get_x();
				y = simarray[i]->get_y();
				dist[i] = find_distance(position_x,position_y,x,y);
			}

			sort_descending(dist,simarray,sim_count);

			for(i=0;i<p;i++)
				if(my_rank == i)
					mask[i]=0;
				else
					mask[i]=1;
		
			i = sim_count-capacity_limit;
			
			for(j=0;j<i;j++)
			{
				target[j]=find_nearest_player(simarray[j]->get_x(),simarray[j]->get_y(),my_rank,positionx,positiony,p);
				//printf("%d : Target for sim %d is %d\n",my_rank,j,target[j]);
			}
			
			for(j=0;j<p;j++)
			{
				if(j==my_rank)
					continue;
				if(i<=0)
					nsim=0;
				else
					nsim=count(target,i,j);
				MPI_Isend(&nsim,1,MPI_INT,j,tag,MPI_COMM_WORLD,&req[j]);
				curr_message_counter++;
				mesg_byte_counter+=4;
				//printf("%d : Sent to %d\n",my_rank,j);
			}
			MPI_Barrier(MPI_COMM_WORLD);
			for(j=0;j<p;j++)
			{
				if(j==my_rank)
					continue;
				MPI_Irecv(&query[j],1,MPI_INT,j,tag,MPI_COMM_WORLD,&rep[j]);
				//printf("%d : Receiving from %d\n",my_rank,j);
			}

			MPI_Barrier(MPI_COMM_WORLD);

			// Semaphore for first round of message passing
			wait_flag=1;
			while(1)
			{
				//printf("%d : %d\n",my_rank,wait_flag);
				for(j=0;j<p;j++)
				{
					if(j==my_rank)
						continue;
					MPI_Test(&rep[j],&flag[j],&status[j]);
					if(flag[j]==0)
						wait_flag=0;
					else
						wait_flag=1;
				}
				if(wait_flag==1)
				{
					int temp_scount = sim_count;
					int val,tnum;
					for(j=0;j<p;j++)
					{
						mask[j]=-1;
						if(j==my_rank)
							continue;
						//printf("%d : Query = %d\n",my_rank,query[j]);
						if(query[j]==0)
							continue;
						if(temp_scount >= capacity_limit)
						{
							val=-1;
							MPI_Isend(&val,1,MPI_INT,j,tag,MPI_COMM_WORLD,&req[j]);
							curr_message_counter++;
							mesg_byte_counter+=4;
							//printf("%d : Sending to %d : %d\n",my_rank,j,val);
						}
						else
						{
							if(temp_scount+query[j] > capacity_limit)
							{
								tnum=capacity_limit-temp_scount;
								MPI_Isend(&tnum,1,MPI_INT,j,tag,MPI_COMM_WORLD,&req[j]);
								curr_message_counter++;
								mesg_byte_counter+=4;
								//printf("%d : Sending to %d : %d\n",my_rank,j,tnum);
								temp_scount=capacity_limit;
								mask[j]=tnum;
							}
							else
							{
								MPI_Isend(&query[j],1,MPI_INT,j,tag,MPI_COMM_WORLD,&req[j]);
								curr_message_counter++;
								mesg_byte_counter+=4;
								//printf("%d : Sending to %d : %d\n",my_rank,j,query[j]);
								temp_scount+=query[j];
								mask[j]=query[j];
							}
						}
					}
					break;
				}
			}
			// Semaphore Ends here
		
			MPI_Barrier(MPI_COMM_WORLD);
			
			// Receive messages containing number of sims accepted
			for(j=0;j<p;j++)
			{
				if(j==my_rank)
					continue;
				if(count(target,i,j)==0)
					continue;  /** No sims sent to these players **/
				
				MPI_Irecv(&query[j],1,MPI_INT,j,tag,MPI_COMM_WORLD,&rep[j]);
			}

			// Now send sims to the other players.
			// Modify your sim list.
			wait_flag=1;
			while(1)
			{
				for(j=0;j<p;j++)
				{
					if(j==my_rank)
						continue;
					if(count(target,i,j)==0)
						continue;
					MPI_Test(&rep[j],&flag[j],&status[j]);
					if(flag[j]==0)
						wait_flag=0;
					else
						wait_flag=1;
				}
				if(wait_flag==1)
				{
					int ncount=0;
					int *count;
					count=(int *)malloc(p*sizeof(int));
					for(j=0;j<p;j++)
						count[j]=0;
					k = sim_count;

					MPI_Address(&mysim_sent,&add[0]);
					MPI_Address(&(mysim_sent.pos_x),&add[1]);
					MPI_Address(&(mysim_sent.pos_y),&add[2]);
					MPI_Address(&(mysim_sent.head_theta),&add[3]);
					MPI_Address(&(mysim_sent.vel_s),&add[4]);
					MPI_Address(&(mysim_sent.it_flag),&add[5]);
					MPI_Address(&(mysim_sent.colorR),&add[6]);
					MPI_Address(&(mysim_sent.colorG),&add[7]);
					MPI_Address(&(mysim_sent.colorB),&add[8]);

					disp[0]=add[1]-add[0];
					disp[1]=add[2]-add[0];
					disp[2]=add[3]-add[0];
					disp[3]=add[4]-add[0];
					disp[4]=add[5]-add[0];
					disp[5]=add[6]-add[0];
					disp[6]=add[7]-add[0];
					disp[7]=add[8]-add[0];
				
					MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
					MPI_Type_commit(&new_sim_type);
					
					for(j=0;j<i;j++)
					{
							if(count[target[j]] < query[target[j]])
							{
								mysim_sent.pos_x=simarray[j]->get_x();
								mysim_sent.pos_y=simarray[j]->get_y();
								mysim_sent.head_theta=simarray[j]->get_head_theta();
								mysim_sent.vel_s=simarray[j]->get_vel_s();
								if(simarray[j]->is_it())
									mysim_sent.it_flag='1';
								else
									mysim_sent.it_flag='0';
								mysim_sent.colorR=simarray[j]->get_colorR();
								mysim_sent.colorG=simarray[j]->get_colorG();
								mysim_sent.colorB=simarray[j]->get_colorB();
								
								MPI_Isend(&mysim_sent,1,new_sim_type,target[j],tag,MPI_COMM_WORLD,&req[j]);
								curr_message_counter++;
								mesg_byte_counter+=45;
								//printf("%d : Sent sim just after (%f,%f,%f,%f,%c,%d,%d,%d)\n",my_rank,mysim_sent.pos_x,mysim_sent.pos_y,mysim_sent.head_theta,mysim_sent.vel_s,mysim_sent.it_flag,mysim_sent.colorR,mysim_sent.colorG,mysim_sent.colorB);
								//printf("%d : Sending sim number %d to %d\n",my_rank,j,target[j]);
								count[target[j]]++;
								delete sims[j];
								simarray[j]=NULL;
								sim_count--;
							}
					}
					for(j=0;j<k;j++)
					{
						if(simarray[j]!=NULL)
							simarray[ncount++]=simarray[j];
					}
					break;
				}
			}

			MPI_Barrier(MPI_COMM_WORLD);
			
			// Now wait for sims that you accepted to arrive
			int rscount=0;
			for(j=0;j<p;j++)
			{
				if(j==my_rank)
					continue;
				if(mask[j]!=-1)
				{
					for(k=0;k<mask[j];k++)
					{
						//MPI_Irecv(&mysim_recv[rscount],1,new_sim_type,j,tag,MPI_COMM_WORLD,&rep[rscount]);
						MPI_Address(&mysim_recv[rscount],&add[0]);
						MPI_Address(&(mysim_recv[rscount].pos_x),&add[1]);
						MPI_Address(&(mysim_recv[rscount].pos_y),&add[2]);
						MPI_Address(&(mysim_recv[rscount].head_theta),&add[3]);
						MPI_Address(&(mysim_recv[rscount].vel_s),&add[4]);
						MPI_Address(&(mysim_recv[rscount].it_flag),&add[5]);
						MPI_Address(&(mysim_recv[rscount].colorR),&add[6]);
						MPI_Address(&(mysim_recv[rscount].colorG),&add[7]);
						MPI_Address(&(mysim_recv[rscount].colorB),&add[8]);

						disp[0]=add[1]-add[0];
						disp[1]=add[2]-add[0];
						disp[2]=add[3]-add[0];
						disp[3]=add[4]-add[0];
						disp[4]=add[5]-add[0];
						disp[5]=add[6]-add[0];
						disp[6]=add[7]-add[0];
						disp[7]=add[8]-add[0];
						
						MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
						MPI_Type_commit(&new_sim_type);
					
						MPI_Recv(&mysim_recv[rscount],1,new_sim_type,j,tag,MPI_COMM_WORLD,&stat);
						//printf("%d : Received sim just after (%f,%f,%f,%f,%c,%d,%d,%d)\n",my_rank,mysim_recv[rscount].pos_x,mysim_recv[rscount].pos_y,mysim_recv[rscount].head_theta,mysim_recv[rscount].vel_s,mysim_recv[rscount].it_flag,mysim_recv[rscount].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB);
						rscount++;
					}
				}
			}
		
			//printf("%d : Received sims = %d\n",my_rank,rscount);
			/*while(1)
			{
				for(j=0;j<rscount;j++)
				{
					MPI_Test(&rep[j],&flag[j],&status[j]);
					if(flag[j]==0)
						wait_flag=0;
					else
						wait_flag=1;
				}
				if(wait_flag==1)
				{*/
					for(j=0;j<rscount;j++)
					{
						/*simarray[sim_count]->pos_x=mysim_recv[j].pos_x;
						simarray[sim_count]->temp_pos_x=mysim_recv[j].temp_pos_x;
						simarray[sim_count]->pos_y=mysim_recv[j].pos_y;
						simarray[sim_count]->temp_pos_y=mysim_recv[j].temp_pos_y;
						simarray[sim_count]->head_theta=mysim_recv[j].head_theta;
						simarray[sim_count]->temp_head_theta=mysim_recv[j].temp_head_theta;
						simarray[sim_count]->vel_s=mysim_recv[j].vel_s;
						if(mysim_recv[j].it_flag=='1')
							simarray[sim_count]->it_flag=true;
						else
							simarray[sim_count]->it_flag=false;
						if(mysim_recv[j].draws=='1')
							simarray[sim_count]->draws=true;
						else
							simarray[sim_count]->draws=false;
						simarray[sim_count]->colorR=mysim_recv[j].colorR;
						simarray[sim_count]->colorG=mysim_recv[j].colorG;
						simarray[sim_count]->colorB=mysim_recv[j].colorB;*/

						if(mysim_recv[j].it_flag=='1')
							simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,true,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,particleRes,engine,true);
						else
							simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,false,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,particleRes,engine,true);
						//printf("%d : Received sim (%d,%d,%d)\n",my_rank,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB);
						sim_count++;
					}
					/*break;
				}
			}*/
			/*printf("Sim Stats for %d\n----------------\n\n",my_rank);
			printf("%d : %d :: Sim count = %d\n",my_rank,round_counter,sim_count);
			for(j=0;j<sim_count;j++)
			{
				printf("X : %f\n",simarray[j]->get_x());
				printf("Y : %f\n",simarray[j]->get_y());
			}*/
		}
		numsims=sim_count;
		total_mesg+=curr_message_counter;
  		gettimeofday(&curr_time,(struct timezone *)0);
  		ctime=(double)curr_time.tv_sec + ((double)curr_time.tv_usec)/((double)1000000) - start_time;
		//printf("%d : End of round %d : %d,%f\n",my_rank,round_counter,curr_message_counter,(double)(((double)total_mesg)/((double)round_counter)));
	    //printf("%d : Current time taken : %f\n",my_rank,ctime);
		if(round_counter==MAX_ROUNDS)
		{
			printf("Stats for node %d\n-------------------\n\nTotal number of rounds = %d\nTotal number of messages passed = %d\nTotal number of bytes transmitted = %d\nTotal time taken = %f\n\n",my_rank,round_counter,total_mesg,mesg_byte_counter,ctime);
			exit(0);
		}
	  }
	  
	  if(METRIC_FOR_LOAD_BALANCING == 2)    /**** Bounding Box ****/
	  {
		/**** Lock step function -- SIM CALCULATIONS ****/
		
		double *temp_sim_index;
		int tcount=0;
		int rscount=0;
		int temp_sim_count;
		int *accept_count;
		int other_count;
		int *accept_list;
		int *sim_mask;
		int *recv_acc;
		int ncount;
		int count;
		double oldx = position_x;
		double oldy = position_y;
		double *recv_buf;
		struct bounding_box temp_box;
		int *sent_count;
		sent_count=(int *)malloc(p*sizeof(int));
		accept_count=(int *)malloc(p*sizeof(int));
		recv_buf=(double *)malloc(1000*sizeof(double));
		accept_list=(int *)malloc(1000*sizeof(int));
		temp_sim_index=(double *)malloc(2*sim_count*sizeof(double));
		sim_mask=(int *)malloc(sim_count*sizeof(int));
		recv_acc=(int *)malloc(sim_count*sizeof(int));
		
		for(i=0;i<p;i++)
			mask[i]=0;

		curr_message_counter=0;
		round_counter++;
		
		//for(i=0; i<sim_count;i++)
		//	simarray[i]->update();   /***   GET THIS FROM SHANE  ***/
		
		position_x = player.x;
		position_y = player.y;
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		
		/*my_box[0]=bregions[my_rank].x1=bregions[my_rank].x1+position_x-oldx;
		my_box[1]=bregions[my_rank].y1=bregions[my_rank].y1+position_y-oldy;
		my_box[2]=bregions[my_rank].x2=bregions[my_rank].x2+position_x-oldx;
		my_box[3]=bregions[my_rank].y2=bregions[my_rank].y2+position_y-oldy;*/
	    

		my_box[0]=bregions[my_rank].x1=mybox.x1+position_x-oldx;
		my_box[1]=bregions[my_rank].y1=mybox.y1+position_y-oldy;
		my_box[2]=bregions[my_rank].x2=mybox.x2+position_x-oldx;
		my_box[3]=bregions[my_rank].y2=mybox.y2+position_y-oldy;
		
		make_bounding_box(&mybox,my_box);
		regions[my_rank][0]=bregions[my_rank].x1;
		regions[my_rank][1]=bregions[my_rank].y1;
		regions[my_rank][2]=bregions[my_rank].x2;
		regions[my_rank][3]=bregions[my_rank].y2;
		//printf("%d x %d bounding box\n",abs((int)(bregions[my_rank].x1-bregions[my_rank].x2)),abs((int)(bregions[my_rank].y1-bregions[my_rank].y2)));
		/*boxRes = new KrBoxResource( "", (abs((int)(bregions[my_rank].x1-bregions[my_rank].x2)))/4,
						(abs((int)(bregions[my_rank].y1-bregions[my_rank].y2)))/4, &gray, 1, 0);
		box = new KrBox(boxRes);
		engine->Tree()->AddNode( 0, box );
		box->SetPos(bregions[my_rank].x1,bregions[my_rank].y1);
		*/
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(regions[i],4,MPI_DOUBLE,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
			curr_message_counter+=3;
			mesg_byte_counter+=48;
		}
		for(i=0;i<p;i++)
		{
			make_bounding_box(&bregions[i],regions[i]);
			regulate(&bregions[i]);
		}
		// Start the protocol. First decide which sims to send to other players.
		// Send sims if they lie in the overlapping region.
		// Accept sims only if your bounding box size deos not increase.


		for(j=0;j<sim_count;j++)
			sim_mask[j]=-1;
		
		// Decide which sims to send to whom
		for(i=0;i<p;i++)
		{
			if(i==my_rank)
				continue;
			if(overlap(mybox,bregions[i]) == 1)
			{
				temp_box=intersection(mybox,bregions[i]);
				for(j=0;j<sim_count;j++)
				{
					if(sim_mask[j]!=-1)
						continue;
					if(present(simarray[j]->get_x(),simarray[j]->get_y(),temp_box)==1 || present(simarray[j]->get_x(),simarray[j]->get_y(),temp_box)==2)
						sim_mask[j]=i;
				}
			}
		}

		for(i=0;i<p;i++)
		{
			if(i==my_rank)
				continue;
			tcount=0;
			temp_sim_index[0]=-1;
			if(overlap(mybox,bregions[i]) == 0)
			{
				MPI_Isend(temp_sim_index,1,MPI_DOUBLE,i,tag,MPI_COMM_WORLD,&req[i]);
				curr_message_counter++;
				mesg_byte_counter+=8;
				sent_count[i]=1;
				continue;
			}
			for(j=0;j<sim_count;j++)
			{
				if(sim_mask[j]==i)
				{
					temp_sim_index[tcount++]=simarray[j]->get_x();
					temp_sim_index[tcount++]=simarray[j]->get_y();
				}
			}
			if(tcount==0)
				tcount=1;
			MPI_Isend(temp_sim_index,tcount,MPI_DOUBLE,i,tag,MPI_COMM_WORLD,&req[i]);
			curr_message_counter++;
			mesg_byte_counter+=8*tcount;
			sent_count[i]=tcount;
		}
		MPI_Barrier(MPI_COMM_WORLD);
		
		// Now receive the sims
		for(i=0;i<p;i++)
		{
			if(i==my_rank)
				continue;
			// Use blocking send because packets will already have been sent out anyway,
			// assuming all processes are still alive
			temp_box=mybox;
			MPI_Recv(recv_buf,1000,MPI_DOUBLE,i,tag,MPI_COMM_WORLD,&status[i]);
			MPI_Get_count(&status[i],MPI_DOUBLE,&count);
			accept_count[i]=0;
			if(!(count==1 && recv_buf[0]==-1))
			{
				for(j=0;j<count;j=j+2)
				{
					if(not_increases(recv_buf[j],recv_buf[j+1],simarray,sim_count))
						accept_list[accept_count[i]++]=j/2;
				}
				if(accept_count[i]==0)
				{
					accept_list[0]=-1;
					MPI_Isend(accept_list,1,MPI_INT,i,tag+50,MPI_COMM_WORLD,&req[i]);
					curr_message_counter++;
					mesg_byte_counter+=4;
					mask[i]=-1;
				}
				else
				{
					MPI_Isend(accept_list,accept_count[i],MPI_INT,i,tag+50,MPI_COMM_WORLD,&req[i]);
					curr_message_counter++;
					mesg_byte_counter+=4*accept_count[i];
				}
			}
			else
				mask[i]=-1;
		}
		MPI_Barrier(MPI_COMM_WORLD);
	
		k=sim_count;
		temp_sim_count=sim_count;
		for(i=0;i<p;i++)
		{
			if(i==my_rank)
				continue;
			if(overlap(mybox,bregions[i]) == 0 || sent_count[i]==1)
				continue;
			MPI_Recv(recv_acc,1000,MPI_INT,i,tag+50,MPI_COMM_WORLD,&status[i]);
			MPI_Get_count(&status[i],MPI_INT,&count);

			if(count==1 && recv_acc[0]==-1)
				continue;
			tcount=0;
			other_count=0;
					
			MPI_Address(&mysim_sent,&add[0]);
			MPI_Address(&(mysim_sent.pos_x),&add[1]);
			MPI_Address(&(mysim_sent.pos_y),&add[2]);
			MPI_Address(&(mysim_sent.head_theta),&add[3]);
			MPI_Address(&(mysim_sent.vel_s),&add[4]);
			MPI_Address(&(mysim_sent.it_flag),&add[5]);
			MPI_Address(&(mysim_sent.colorR),&add[6]);
			MPI_Address(&(mysim_sent.colorG),&add[7]);
			MPI_Address(&(mysim_sent.colorB),&add[8]);

			disp[0]=add[1]-add[0];
			disp[1]=add[2]-add[0];
			disp[2]=add[3]-add[0];
			disp[3]=add[4]-add[0];
			disp[4]=add[5]-add[0];
			disp[5]=add[6]-add[0];
			disp[6]=add[7]-add[0];
			disp[7]=add[8]-add[0];
			
			MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
			MPI_Type_commit(&new_sim_type);
			
			for(j=0;j<temp_sim_count;j++)
			{
				if(sim_mask[j]==i)
				{
					if(other_count>=count)
						break;
					if(simarray[j]==NULL)
						continue;
					if(recv_acc[other_count]==tcount/2)
					{
						other_count++;
						mysim_sent.pos_x=simarray[j]->get_x();
						mysim_sent.pos_y=simarray[j]->get_y();
						mysim_sent.head_theta=simarray[j]->get_head_theta();
						mysim_sent.vel_s=simarray[j]->get_vel_s();
						if(simarray[j]->is_it())
							mysim_sent.it_flag='1';
						else
							mysim_sent.it_flag='0';
						mysim_sent.colorR=simarray[j]->get_colorR();
						mysim_sent.colorG=simarray[j]->get_colorG();
						mysim_sent.colorB=simarray[j]->get_colorB();
								
						MPI_Isend(&mysim_sent,1,new_sim_type,i,tag+100,MPI_COMM_WORLD,&req[j]);
						curr_message_counter++;
						mesg_byte_counter+=45;
						//printf("%d : %d : Sent sim to %d just after (%f,%f,%f,%f,%c,%d,%d,%d)\n",my_rank,round_counter,i,mysim_sent.pos_x,mysim_sent.pos_y,mysim_sent.head_theta,mysim_sent.vel_s,mysim_sent.it_flag,mysim_sent.colorR,mysim_sent.colorG,mysim_sent.colorB);
						
						delete sims[j];
						simarray[j]=NULL;
						sim_count--;
					}
					tcount+=2;
				}
			}
		}
		
		ncount=0;
		for(j=0;j<k;j++)
		{
			if(simarray[j]!=NULL)
				simarray[ncount++]=simarray[j];
		}

		MPI_Barrier(MPI_COMM_WORLD);

		rscount=0;
		for(i=0;i<p;i++)
		{
			if(i==my_rank)
				continue;
			if(mask[i]==-1)
				continue;
			for(j=0;j<accept_count[i];j++)
			{
				MPI_Address(&mysim_recv[rscount],&add[0]);
				MPI_Address(&(mysim_recv[rscount].pos_x),&add[1]);
				MPI_Address(&(mysim_recv[rscount].pos_y),&add[2]);
				MPI_Address(&(mysim_recv[rscount].head_theta),&add[3]);
				MPI_Address(&(mysim_recv[rscount].vel_s),&add[4]);
				MPI_Address(&(mysim_recv[rscount].it_flag),&add[5]);
				MPI_Address(&(mysim_recv[rscount].colorR),&add[6]);
				MPI_Address(&(mysim_recv[rscount].colorG),&add[7]);
				MPI_Address(&(mysim_recv[rscount].colorB),&add[8]);

				disp[0]=add[1]-add[0];
				disp[1]=add[2]-add[0];
				disp[2]=add[3]-add[0];
				disp[3]=add[4]-add[0];
				disp[4]=add[5]-add[0];
				disp[5]=add[6]-add[0];
				disp[6]=add[7]-add[0];
				disp[7]=add[8]-add[0];
				
				MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
				MPI_Type_commit(&new_sim_type);
				
				
				MPI_Recv(&mysim_recv[rscount],1,new_sim_type,i,tag+100,MPI_COMM_WORLD,&stat);
				//printf("%d : %d : Received sim just after (%f,%f,%f,%f,%c,%d,%d,%d)\n",my_rank,round_counter,mysim_recv[rscount].pos_x,mysim_recv[rscount].pos_y,mysim_recv[rscount].head_theta,mysim_recv[rscount].vel_s,mysim_recv[rscount].it_flag,mysim_recv[rscount].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB);
				rscount++;
			}
		}	
	 
		MPI_Barrier(MPI_COMM_WORLD);
		
		for(i=0;i<rscount;i++)
		{
			/*simarray[sim_count]->pos_x=mysim_recv[j].pos_x;
			simarray[sim_count]->temp_pos_x=mysim_recv[j].temp_pos_x;
			simarray[sim_count]->pos_y=mysim_recv[j].pos_y;
			simarray[sim_count]->temp_pos_y=mysim_recv[j].temp_pos_y;
			simarray[sim_count]->head_theta=mysim_recv[j].head_theta;
			simarray[sim_count]->temp_head_theta=mysim_recv[j].temp_head_theta;
			simarray[sim_count]->vel_s=mysim_recv[j].vel_s;
			if(mysim_recv[j].it_flag=='1')
				simarray[sim_count]->it_flag=true;
			else
				simarray[sim_count]->it_flag=false;
			if(mysim_recv[j].draws=='1')
				simarray[sim_count]->draws=true;
			else
				simarray[sim_count]->draws=false;
			simarray[sim_count]->colorR=mysim_recv[j].colorR;
			simarray[sim_count]->colorG=mysim_recv[j].colorG;
			simarray[sim_count]->colorB=mysim_recv[j].colorB;*/
			if(mysim_recv[j].it_flag=='1')
				simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,true,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,particleRes,engine,true);
			else
				simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,false,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,particleRes,engine,true);
			sim_count++;
		}	
	
		/*printf("Sim Stats for %d\n----------------\n\n",my_rank);
		for(j=0;j<sim_count;j++)
		{
			printf("X : %f\n",simarray[j]->get_x());
			printf("Y : %f\n",simarray[j]->get_y());
		}*/
		
		free(recv_buf);
		free(accept_list);
		free(temp_sim_index);
		free(sim_mask);
		free(recv_acc);
	  
		//recompute(&mybox,simarray,sim_count);
		//regulate(&mybox);
		numsims=sim_count;
	    //engine->Tree()->DeleteNode( box);
	    /*delete box;	
	    delete boxRes;*/
		total_mesg+=curr_message_counter;
  		gettimeofday(&curr_time,(struct timezone *)0);
  		ctime=(double)curr_time.tv_sec + ((double)curr_time.tv_usec)/((double)1000000) - start_time;
		//printf("%d : End of round %d : %d,%f\n",my_rank,round_counter,curr_message_counter,(double)(((double)total_mesg)/((double)round_counter)));
	    //printf("%d : Current time taken : %f\n",my_rank,ctime);
	    //printf("%d : Sim count = %d\n",my_rank,sim_count);
		if(round_counter==MAX_ROUNDS)
		{
			printf("Stats for node %d\n-------------------\n\nTotal number of rounds = %d\nTotal number of messages passed = %d\nTotal number of bytes transmitted = %d\nTotal time taken = %f\n\n",my_rank,round_counter,total_mesg,mesg_byte_counter,ctime);
			exit(0);
		}
	  }
	 
      if(capacity_limit<NUMSIMS)
			  capacity_limit = NUMSIMS + 2;
	  else
			  capacity_limit = NUMSIMS - 2;
	  
	  }
	  break;

	default:
	  break;
	}

    }

  delete engine;

  SDL_Quit();	
  
  MPI_Finalize();
  
  return 0;
}

