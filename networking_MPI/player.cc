#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "mpi.h"
#include "../code/sim.cc"

#define MAX_ROUNDS 10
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
		if(sarr[i]->get_x() <= maxx)
		{
			maxx=sarr[i]->get_x();
			assy=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() <= maxy)
		{
			maxy=sarr[i]->get_y();
			assx=sarr[i]->get_x();
		}
		if(sarr[i]->get_x() >= minx)
		{
			minx=sarr[i]->get_x();
			asny=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() <= miny)
		{
			miny=sarr[i]->get_y();
			asnx=sarr[i]->get_x();
		}
	}
	b.x1=minx;
	b.y1=miny;
	b.x2=maxx;
	b.y2=maxy;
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
			asnx=miny;
			asny=minx;
		}
		if(sarr[i]->get_x() <= maxx)
		{
			maxx=sarr[i]->get_x();
			assy=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() <= maxy)
		{
			maxy=sarr[i]->get_y();
			assx=sarr[i]->get_x();
		}
		if(sarr[i]->get_x() >= minx)
		{
			minx=sarr[i]->get_x();
			asny=sarr[i]->get_y();
		}
		if(sarr[i]->get_y() <= miny)
		{
			miny=sarr[i]->get_y();
			asnx=sarr[i]->get_x();
		}
	}
	b->x1=minx;
	b->y1=miny;
	b->x2=maxx;
	b->y2=maxy;
	return;
}



int main(int argc, char *argv[])
{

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
	int capacity_limit = 3;			/**** Maximum number of sims that the player is able to handle ****/
	double position_x;					/**** X-coordinate of player in space ****/
	double position_y;					/**** Y-coordinate of player in space ****/
	double *positionx;					/**** X-coordinates of other players ****/
	double *positiony;					/**** Y-coordinates of other players ****/
	
	
	FILE *pt;
	char myrank[25];
	int i,j,k;
	int rounds;						/**** Number of rounds of play ****/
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
	char temp[]="local_box_data.";
	char temp_str[10];
	Sim *test_sim;
	
	my_sim mysim_sent;
	my_sim *mysim_recv;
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
	disp[1]=add[2]-add[1];
	disp[2]=add[3]-add[2];
	disp[3]=add[4]-add[3];
	disp[4]=add[5]-add[4];
	disp[5]=add[6]-add[5];
	disp[6]=add[7]-add[6];
	disp[7]=add[8]-add[7];

	MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
	MPI_Type_commit(&new_sim_type);
					
	mysim_recv=(my_sim *)malloc(p*sizeof(my_sim));
	positionx = (double *)malloc(p*sizeof(double));
	positiony = (double *)malloc(p*sizeof(double));
	mask = (int *)malloc(p*sizeof(int));
	flag = (int *)malloc(p*sizeof(int));
	query = (int *)malloc(p*sizeof(int));
	status = (MPI_Status *)malloc(p*sizeof(MPI_Status));
	req = (MPI_Request *)malloc(p*sizeof(MPI_Request));
	rep = (MPI_Request *)malloc(p*sizeof(MPI_Request));
	
	sprintf(myrank,"%d",my_rank);
	pt=fopen(strcat(temp,myrank),"r");
	
	fscanf(pt,"%d",&sim_count);
	dist = (double *)malloc(sim_count*sizeof(double));
	target = (int *)malloc(sim_count*sizeof(int));
	
	//for(i=0;i<sim_count;i++)
	//	simarray[i]=simlist->pop_front();

	// Creating some sims
	
	if(my_rank==0)
	{
		test_sim=(Sim *)malloc(5*sizeof(Sim));
		sim_count=5;
		test_sim[0]=Sim(2.2,1.5,0.1,10.0,true,40,20,50,NULL,NULL,false);
		test_sim[1]=Sim(3.8,2.8,1.9,20.0,false,80,10,32,NULL,NULL,false);
		test_sim[2]=Sim(5.0,1.2,1.1,15.0,false,22,77,6,NULL,NULL,false);
		test_sim[3]=Sim(3.56,2.2,0.54,5.3,false,63,44,99,NULL,NULL,false);
		test_sim[4]=Sim(2.6,2.6,2.34,25.1,false,33,19,12,NULL,NULL,false);

		simarray[0]=&test_sim[0];
		simarray[1]=&test_sim[1];
		simarray[2]=&test_sim[2];
		simarray[3]=&test_sim[3];
		simarray[4]=&test_sim[4];
	}
	if(my_rank==1)
	{
		test_sim=(Sim *)malloc(1*sizeof(Sim));
		sim_count=1;
		test_sim[0]=Sim(6.1,5.6,1.0,9.1,false,10,62,7,NULL,NULL,false);

		simarray[0]=&test_sim[0];
	}
	if(my_rank==2)
	{
		test_sim=(Sim *)malloc(3*sizeof(Sim));
		sim_count=3;
		test_sim[0]=Sim(3.6,4.1,0.5,81.0,false,74,12,43,NULL,NULL,false);
		test_sim[1]=Sim(3.32,3.4,3.1,2.3,false,75,2,61,NULL,NULL,false);
		test_sim[2]=Sim(3.67,2.1,2.3,45.3,false,51,22,43,NULL,NULL,false);

		simarray[0]=&test_sim[0];
		simarray[1]=&test_sim[1];
		simarray[2]=&test_sim[2];
	}

	if(CENTRALIZED == 1)
	{
		simcount=(int *)malloc(p*sizeof(int));
		simcount[my_rank]=sim_count;
	}

	MPI_Barrier(MPI_COMM_WORLD);
	
	if(METRIC_FOR_LOAD_BALANCING == 1)
	{
		fscanf(pt,"%s",temp_str);
		position_x=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		position_y=atof(temp_str);
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
		}
	}

	if(METRIC_FOR_LOAD_BALANCING == 2)
	{
		bregions=(struct bounding_box *)malloc(p*sizeof(struct bounding_box));
		regions=(double **)malloc(p*sizeof(double *));
		for(i=0;i<p;i++)
			regions[i]=(double *)malloc(4*sizeof(double));
	
		fscanf(pt,"%s",temp_str);
		position_x=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		position_y=atof(temp_str);
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		
		fscanf(pt,"%s",temp_str);
		my_box[0]=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		my_box[1]=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		my_box[2]=atof(temp_str);
		fscanf(pt,"%s",temp_str);
		my_box[3]=atof(temp_str);
		make_bounding_box(&mybox,my_box);
	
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
		}
		for(i=0;i<p;i++)
		{
			make_bounding_box(&bregions[i],regions[i]);
			regulate(&bregions[i]);
		}
	}

	fclose(pt);

	/*for(i=0;i<p;i++)
		printf("%d) %d:%d :: %d:%d\n",my_rank,regions[i][0],regions[i][1],regions[i][2],regions[i][3]);*/
	

	for(rounds=1;rounds<=MAX_ROUNDS;rounds++)
	{
	  if(METRIC_FOR_LOAD_BALANCING == 1)
	  {
		/**** Lock step function -- SIM CALCULATIONS ****/
	
		/*for(i=0;i<sim_count;i++)
			simarray[i]->update();
		position_x = calc_player_pos_x();
		position_y = calc_player_pos_y();*/
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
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
							//printf("%d : Sending to %d : %d\n",my_rank,j,val);
						}
						else
						{
							if(temp_scount+query[j] > capacity_limit)
							{
								tnum=capacity_limit-temp_scount;
								MPI_Isend(&tnum,1,MPI_INT,j,tag,MPI_COMM_WORLD,&req[j]);
								//printf("%d : Sending to %d : %d\n",my_rank,j,tnum);
								temp_scount=capacity_limit;
								mask[j]=tnum;
							}
							else
							{
								MPI_Isend(&query[j],1,MPI_INT,j,tag,MPI_COMM_WORLD,&req[j]);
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
					disp[1]=add[2]-add[1];
					disp[2]=add[3]-add[2];
					disp[3]=add[4]-add[3];
					disp[4]=add[5]-add[4];
					disp[5]=add[6]-add[5];
					disp[6]=add[7]-add[6];
					disp[7]=add[8]-add[7];
				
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
								//printf("%d : Sending sim number %d to %d\n",my_rank,j,target[j]);
								count[target[j]]++;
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
						disp[1]=add[2]-add[1];
						disp[2]=add[3]-add[2];
						disp[3]=add[4]-add[3];
						disp[4]=add[5]-add[4];
						disp[5]=add[6]-add[5];
						disp[6]=add[7]-add[6];
						disp[7]=add[8]-add[7];
				
						MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
						MPI_Type_commit(&new_sim_type);
					
						MPI_Recv(&mysim_recv[rscount],1,new_sim_type,j,tag,MPI_COMM_WORLD,&stat);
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
							simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,true,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,NULL,NULL,false);
						else
							simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,false,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,NULL,NULL,false);
						sim_count++;
					}
					/*break;
				}
			}*/
			printf("Sim Stats for %d\n----------------\n\n",my_rank);
			for(j=0;j<sim_count;j++)
			{
				printf("X : %f\n",simarray[j]->get_x());
				printf("Y : %f\n",simarray[j]->get_y());
			}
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
		
		//for(i=0; i<sim_count;i++)
		//	simarray[i]->update();   /***   GET THIS FROM SHANE  ***/
		
		//position_x = calc_player_pos_x();
		//position_y = calc_player_pos_y();
		positionx[my_rank]=position_x;
		positiony[my_rank]=position_y;
		my_box[0]=bregions[my_rank].x1=bregions[my_rank].x1+position_x-oldx;
		my_box[1]=bregions[my_rank].y1=bregions[my_rank].y1+position_y-oldy;
		my_box[2]=bregions[my_rank].x2=bregions[my_rank].x2+position_x-oldx;
		my_box[3]=bregions[my_rank].y2=bregions[my_rank].y2+position_y-oldy;
		make_bounding_box(&mybox,my_box);
		regions[my_rank][0]=bregions[my_rank].x1;
		regions[my_rank][1]=bregions[my_rank].y1;
		regions[my_rank][2]=bregions[my_rank].x2;
		regions[my_rank][3]=bregions[my_rank].y2;
		for(i=0;i<p;i++)
		{
			MPI_Bcast(&positionx[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(&positiony[i],1,MPI_DOUBLE,i,MPI_COMM_WORLD);
			MPI_Bcast(regions[i],4,MPI_DOUBLE,i,MPI_COMM_WORLD);
			if(CENTRALIZED == 1)
				MPI_Bcast(&simcount[i],1,MPI_INT,i,MPI_COMM_WORLD);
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
				int position;
				for(j=0;j<count;j=j+2)
				{
					if(present(mybox.x1,mybox.y1,bregions[i]))
						position=1;
					if(present(mybox.x1,mybox.y2,bregions[i]))
						position=2;
					if(present(mybox.x2,mybox.y1,bregions[i]))
						position=3;
					if(present(mybox.x2,mybox.y2,bregions[i]))
						position=4;
					if(not_increases(recv_buf[j],recv_buf[j+1],simarray,sim_count))
						accept_list[accept_count[i]++]=j/2;
				}
				if(accept_count[i]==0)
				{
					accept_list[0]=-1;
					MPI_Isend(accept_list,1,MPI_INT,i,tag+50,MPI_COMM_WORLD,&req[i]);
					mask[i]=-1;
				}
				else
					MPI_Isend(accept_list,accept_count[i],MPI_INT,i,tag+50,MPI_COMM_WORLD,&req[i]);
			}
			else
				mask[i]=-1;
		}
		MPI_Barrier(MPI_COMM_WORLD);
	
		k=sim_count;
		for(i=0;i<p;i++)
		{
			if(i==my_rank)
				continue;
			if(overlap(mybox,bregions[i]) == 0 || sent_count[i]==1)
				continue;
			MPI_Recv(recv_acc,1000,MPI_INT,i,tag+50,MPI_COMM_WORLD,&status[i]);
			MPI_Get_count(&status[i],MPI_INT,&count);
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
			disp[1]=add[2]-add[1];
			disp[2]=add[3]-add[2];
			disp[3]=add[4]-add[3];
			disp[4]=add[5]-add[4];
			disp[5]=add[6]-add[5];
			disp[6]=add[7]-add[6];
			disp[7]=add[8]-add[7];
			
			MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
			MPI_Type_commit(&new_sim_type);
			
			temp_sim_count=sim_count;
			for(j=0;j<temp_sim_count;j++)
			{
				if(sim_mask[j]==i)
				{
					if(other_count>=count)
						break;
					if(recv_acc[other_count++]==tcount/2)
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
								
						MPI_Isend(&mysim_sent,1,new_sim_type,i,tag+100,MPI_COMM_WORLD,&req[j]);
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
				disp[1]=add[2]-add[1];
				disp[2]=add[3]-add[2];
				disp[3]=add[4]-add[3];
				disp[4]=add[5]-add[4];
				disp[5]=add[6]-add[5];
				disp[6]=add[7]-add[6];
				disp[7]=add[8]-add[7];
				
				MPI_Type_struct(8,blength,disp,stype,&new_sim_type);
				MPI_Type_commit(&new_sim_type);
					
				MPI_Recv(&mysim_recv[rscount],1,new_sim_type,i,tag+100,MPI_COMM_WORLD,&stat);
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
				simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,true,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,NULL,NULL,false);
			else
				simarray[sim_count]=new Sim(mysim_recv[j].pos_x,mysim_recv[j].pos_y,mysim_recv[j].head_theta,mysim_recv[j].vel_s,false,mysim_recv[j].colorR,mysim_recv[j].colorG,mysim_recv[j].colorB,NULL,NULL,false);
			sim_count++;
		}	
	
		printf("%d : Current sim-count = %d\n",my_rank,sim_count);
		printf("Sim Stats for %d\n----------------\n\n",my_rank);
		for(j=0;j<sim_count;j++)
		{
			printf("X : %f\n",simarray[j]->get_x());
			printf("Y : %f\n",simarray[j]->get_y());
		}
		
		free(recv_buf);
		free(accept_list);
		free(temp_sim_index);
		free(sim_mask);
		free(recv_acc);
	  
		recompute(&mybox,simarray,sim_count);
	  }

	}

	MPI_Finalize();
	return 0;
}
