#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "mpi.h"
#include "../code/sim.hh"

#define MAX_ROUNDS 100
#define METRIC_FOR_LOAD_BALANCING 1
/* Metric for deciding what algorithm to use for load balancing
 * 1 -- Proximity metric
 */

#define CENTRALIZED 0
/* Metric for choosing centralized load balancing
 * 0 -- Fully decentralized
 * 1 -- Centralized; one of the players knows everything
 */

struct bounding_box
{
	int x1,y1;	/*** x1 < x2 ;; y1 < y2 ***/
	int x2,y2;
};

void regulate(struct bounding_box *b)
{
	int temp;
	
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

void make_bounding_box(struct bounding_box *b,int *arr)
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

int present(int x,int y,struct bounding_box b)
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
		b.x1 = -1;
		b.y1 = -1;
		b.x2 = -1;
		b.y2 = -1;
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

int find_distance(int x1,int y1,int x2,int y2)
{
	return sqrt((x1-x2)*(x1-x2) + (y1-y2)*(y1-y2));
}

void sort_descending(int *dist,Sim **sarray,int n)
{
	int i,j,temp;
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

int find_nearest_player(int x,int y,int me,int *px,int *py,int n)
{
	int i,d,min,index;
	
	for(i=0;i<n;i++)
	{
		if(i==me)
			continue;
		d=find_distance(x,y,px[i],py[i]);
		if(i==0)
			min=d;
		if(d<min)
		{
			min=d;
			index=i;
		}
	}
	return index;
}


main(int argc, char *argv[])
{

	/**** World is a 2-dimensional space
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
	int capacity_limit;				/**** Maximum number of sims that the player is able to handle ****/
	int position_x;					/**** X-coordinate of player in space ****/
	int position_y;					/**** Y-coordinate of player in space ****/
	int *positionx;					/**** X-coordinates of other players ****/
	int *positiony;					/**** Y-coordinates of other players ****/
	
	
	FILE *pt;
	char myrank[25];
	int i,j,k;
	int x,y;
	int *dist;
	int my_box[4];
	int **regions;
	int *mask;						/**** Temporary scratchpad ****/
	char temp[]="local_box_data.";
	char query[30],answer[30];
	Sim *simarray[500];
	MPI_Status status;
	MPI_Request req;
	
	
	MPI_Init(&argc,&argv);
	MPI_Comm_rank(MPI_COMM_WORLD,&my_rank);
	MPI_Comm_size(MPI_COMM_WORLD,&p);

	positionx = (int *)malloc(p*sizeof(int));
	positiony = (int *)malloc(p*sizeof(int));
	mask = (int *)malloc(p*sizeof(int));
	
	sprintf(myrank,"%d",my_rank);
	pt=fopen(strcat(temp,myrank),"r");
	
	fscanf(pt,"%d",&sim_count);
	dist=(int *)malloc(sim_count*sizeof(int));
	
	for(i=0;i<sim_count;i++)
		simarray[i]=simlist->pop_front();
		
	if(CENTRALIZED == 1)
	{
		simcount=(int *)malloc(p*sizeof(int));
		simcount[my_rank]=sim_count;
	}

	MPI_Barrier(MPI_COMM_WORLD);
	
	if(METRIC_FOR_LOAD_BALANCING == 1)
	{
		fscanf(pt,"%d",&position_x);
		fscanf(pt,"%d",&position_y);
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		for(i=0;i<p;i++)
		{
			MPI_Bcast(positionx[i],1,MPI_INT,i,MPI_COMM_WORLD);
			MPI_Bcast(positiony[i],1,MPI_INT,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
		}
	}

	if(METRIC_FOR_LOAD_BALANCING == 2)
	{
		bregions=(struct bounding_box *)malloc(p*sizeof(struct bounding_box));
		regions=(int **)malloc(p*sizeof(int *));
		for(i=0;i<p;i++)
			regions[i]=(int *)malloc(4*sizeof(int));
	
		fscanf(pt,"%d",&position_x);
		fscanf(pt,"%d",&position_y);
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		
		fscanf(pt,"%d",&my_box[0]);
		fscanf(pt,"%d",&my_box[1]);
		fscanf(pt,"%d",&my_box[2]);
		fscanf(pt,"%d",&my_box[3]);
		make_bounding_box(&mybox,my_box);
	
		regions[my_rank][0]=my_box[0];
		regions[my_rank][1]=my_box[1];
		regions[my_rank][2]=my_box[2];
		regions[my_rank][3]=my_box[3];
		for(i=0;i<p;i++)
		{
			MPI_Bcast(positionx[i],1,MPI_INT,i,MPI_COMM_WORLD);
			MPI_Bcast(positiony[i],1,MPI_INT,i,MPI_COMM_WORLD);
			MPI_Bcast(regions[i],4,MPI_INT,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
		}
		for(i=0;i<p;i++)
			make_bounding_box(&bregions[i],regions[i]);
	}

	fclose(pt);
	
	/*for(i=0;i<p;i++)
		printf("%d) %d:%d :: %d:%d\n",my_rank,regions[i][0],regions[i][1],regions[i][2],regions[i][3]);*/
	

/*  Function of each player is to calculate the current position of each sim
 *  and to get it's current direction of movement. From this value, try to 
 *  estimate if it can handle the current load, or if not, try to hand off to
 *  nearest player. 
 *  This judgement will also be based on proximity of sim relative
 *  to current owner and other "near" players.
 *  There are two metrics of proximity :-
 *  1) Closeness to players
 *  2) Bounding box (size and shape, always being a rectangle, is adjustable)
 *  Once player decides it wants to transfer some load to another player, it
 *  parleys with it and tries to make the other player accept it. If accept is
 *  successful, then it transfers control of the sim to the other player,
 *  otherwise it keeps it with itself. If a player receives a request from
 *  another player to accept a sim from it, this player chooses some metric to
 *  see if it is able to accept it; if yes, it accepts it, increases its
 *  simcount, otherwise it declines.
 *  (This is by itself a load-balancing algorithm when the system is in a stable
 *  state).
 *  Transfer of control involves player informing the other player about the 
 *  current position and trajectory of the sim, decreasing its own simcount; 
 *  the recipient player increases its own simcount and records the sim attributes.
 *  Once transfers have been made among all parties, another timestep in the
 *  lock-step mechanism is advanced by computing the current positions of the sims
 *  and communicating with other players. This might involve broadcasting current
 *  value of bounding box, in case that is what we are using (in which case new
 *  values of bounding boxes will also have to be calculated).
 *
 *  Think about messaging model.
 *  Make it flexible, so that different metrics can be used on the fly for 
 *  load balancing, i.e. to enable a player to decide whether to transfer
 *  or not, and to accept or not.
 *  Also decide what exactly to do regarding the bounding boxes, whether they
 *  must be calculated on the fly,a dn also whether they are to be used as
 *  a metric for load balancing.
 */


	for(rounds=0;rounds<MAX_ROUNDS;rounds++)
	{
		/**** Lock step function -- SIM CALCULATIONS ****/
		for(i=0; i < sim_count; i++)
		{
			calc_sim();   /***   GET THIS FROM SHANE  ***/
			position_x = calc_player_pos_x();
			position_y = calc_player_pos_y();
			positionx[my_rank]=position_x;
			positiony[my_rank]=position_y;
			for(i=0;i<p;i++)
			{
				MPI_Bcast(positionx[i],1,MPI_INT,i,MPI_COMM_WORLD);
				MPI_Bcast(positiony[i],1,MPI_INT,i,MPI_COMM_WORLD);
			}
		}

		/* HERE SPECIFIC POLICY STARTS;
		 	* TO IMPLEMENT DIFFERENT LOAD BALANCING POLICIES,
		 * WE MUST CHANGE THE CODE GIVEN BELOW
		 */

		if(sim_count > capacity_limit)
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
		
			// POTENTIAL STRATEGY -- Send messages to all other
			// processes. Make everyone recv a message from
			// all other processes. The processes with which
			// one is parleying get the actual requests, and
			// the others get only blank messages. From then on
			// communication goes on only between interested
			// parties, who have found out each others' identities.
			for(j=0;j<i;j++)
			{
				target=find_nearest_player(simarray[j]->get_x(),simarray[j]->get_y(),my_rank,positionx,positiony,p);
				//parley(target);
				MPI_Isend("TAKE",5,MPI_CHAR,target,tag,MPI_COMM_WORLD,&req);
			}
			MPI_Irecv(query,);
		}
	}

	MPI_Finalize();
}
