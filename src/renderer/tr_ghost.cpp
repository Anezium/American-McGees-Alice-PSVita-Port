#include "tr_local.h"

#include "tr_ghost.h"

template class Container<Particle *>;

#define RED( c )	( ( int )( ( c ) & 0xff ) )
#define GREEN( c )	( ( int )( ( ( c ) >> 8 ) & 0xff ) )
#define BLUE( c )	( ( int )( ( ( c ) >> 16 ) & 0xff ) )

#undef random
#undef crandom
#define random()	( ( rand() & 0x7fff ) / ( ( double )0x7fff ) )
#define crandom()	( 2.0 * ( random() - 0.5 ) )

int frameTime;

float Particle::GetDieTime( void ) {
	return dietime;
}

Vector ParticleEmitter::GetPosition( void ) {
	return position;
}

int ParticleEmitter::GetSrcColor( void ) {
	return srccolor;
}

float ParticleEmitter::GetLightningVar( void ) {
	return lightningvar;
}

int ParticleEmitter::GetLightningSubdivisions( void ) {
	return lightningsubdivisions;
}

float ParticleEmitter::RandomizeRange( float min, float max ) {
	return min + ( max - min ) * ( rand() / ( double )RAND_MAX );
}

float ParticleEmitter::RandomizeAngle( float angle, float var ) {
	float r;

	r = ( rand() - RAND_MAX / 2 ) / ( double )RAND_MAX;
	return angle + r * var;
}

Vector ParticleEmitter::CalculateDirection( float angle ) {
	double a;

	a = angle * ( M_PI / 180.0 );
	return Vector( cos( a ), -sin( a ), 0 );
}

Vector ParticleEmitter::GetVelocity( void ) {
	Vector velocity;

	velocity = CalculateDirection( RandomizeAngle( angle, anglevar ) );
	velocity *= RandomizeRange( minspeed, maxspeed );

	return velocity;
}

Vector ParticleEmitter::GetAcceleration( void ) {
	Vector acceleration;

	acceleration = CalculateDirection( RandomizeAngle( accelangle, accelanglevar ) );
	acceleration *= RandomizeRange( minaccel, maxaccel );
	acceleration += baseacceleration;

	return acceleration;
}

float ParticleEmitter::GetRate( void ) {
	return RandomizeRange( minrate, maxrate );
}

float ParticleEmitter::GetColorRate( void ) {
	return RandomizeRange( mincolorrate, maxcolorrate );
}

int ParticleEmitter::IsParticles( void ) {
	return particles;
}

int ParticleEmitter::IsGravityWell( void ) {
	return gravitywell;
}

int ParticleEmitter::IsBallLightning( void ) {
	return balllightning;
}

int ParticleEmitter::IsSwarm( void ) {
	return swarm;
}

float ParticleEmitter::GetWavyDistance( void ) {
	return RandomizeRange( minwavydist, maxwavydist );
}

int ParticleEmitter::GetBallLightningRadius( void ) {
	return RandomizeRange( minballradius, maxballradius );
}

float ParticleEmitter::GetDieTime( float currentTime ) {
	return RandomizeRange( minlife, maxlife ) + currentTime;
}

float RandomizeRange( float min, float max ) {
	return min + ( max - min ) * ( rand() / ( double )RAND_MAX );
}

Particle::Particle( Vector pos, Vector vel, Vector acc, int srcColor, int dstColor, float colorRate, int wavy, float wavyDist, float currentTime, float dieTime, float maxspeed, Vector parentOrg, int swarm, int freq, int delta ) {
	Vector tempvec;

	position = pos;
	oldposition = pos;
	velocity = vel;
	acceleration = acc;
	color = srcColor;
	srccolor = srcColor;
	dstcolor = dstColor;
	colorrate = colorRate;
	this->wavy = wavy;
	this->swarm = swarm;
	swarmfreq = freq;
	swarmdelta = delta;
	wavydist = wavyDist;
	wavyphase = RandomizeRange( -wavyDist, wavyDist );
	starttime = currentTime;
	dietime = dieTime;
	life = dietime - starttime;
	this->maxspeed = maxspeed;
	swarmcenter = parentOrg;

	tempvec = velocity;
	tempvec.normalize();
	wavydir.x = tempvec.x * cos( M_PI / 2 ) - tempvec.y * sin( M_PI / 2 );
	wavydir.y = tempvec.x * sin( M_PI / 2 ) + tempvec.y * cos( M_PI / 2 );

	srcred = RED( srccolor );
	srcgreen = GREEN( srccolor );
	srcblue = BLUE( srccolor );
	dstred = RED( dstcolor );
	dstgreen = GREEN( dstcolor );
	dstblue = BLUE( dstcolor );
	deltared = dstred - srcred;
	deltagreen = dstgreen - srcgreen;
	deltablue = dstblue - srcblue;
}

void Particle::Update( float currentTime ) {
	float ftime;
	float time2;
	float factor;

	ftime = frameTime / 1000.0;
	time2 = ftime * ftime * 0.5;

	if ( swarm ) {
		if ( !( rand() % swarmfreq ) ) {
			velocity.x = crandom() * maxspeed;
			velocity.y = crandom() * maxspeed;
			velocity.z = crandom() * maxspeed;
		}

		if ( position.x < swarmcenter.x ) {
			velocity.x += swarmdelta;
		} else {
			velocity.x -= swarmdelta;
		}
		if ( position.y < swarmcenter.y ) {
			velocity.y += swarmdelta;
		} else {
			velocity.y -= swarmdelta;
		}
		if ( position.z < swarmcenter.z ) {
			velocity.z += swarmdelta;
		} else {
			velocity.z -= swarmdelta;
		}
	}

	position = oldposition;
	position = position + velocity * ftime + acceleration * time2;
	velocity = velocity + acceleration * ftime;
	oldposition = position;

	if ( wavy ) {
		position += wavydir * ( ( wavydist + wavyphase ) * sin( currentTime + wavyphase ) );
	}

	factor = dietime - currentTime;
	factor = 1.0 - factor / life;
	color = ( (int)( srcred + factor * deltared ) & 0xff ) | ( ( (int)( srcgreen + factor * deltagreen ) & 0xff ) << 8 ) |
		( ( (int)( srcblue + factor * deltablue ) & 0xff ) << 16 );
}

void ParticleEmitter::Load( char **buf_p ) {
	position.x = atoi( COM_ParseExt( buf_p, qtrue ) );
	position.y = atoi( COM_ParseExt( buf_p, qtrue ) );
	position.z = atoi( COM_ParseExt( buf_p, qtrue ) );
	srccolor = atoi( COM_ParseExt( buf_p, qtrue ) );
	dstcolor = atoi( COM_ParseExt( buf_p, qtrue ) );
	mincolorrate = atoi( COM_ParseExt( buf_p, qtrue ) );
	maxcolorrate = atoi( COM_ParseExt( buf_p, qtrue ) );
	minrate = atof( COM_ParseExt( buf_p, qtrue ) );
	maxrate = atof( COM_ParseExt( buf_p, qtrue ) );
	minlife = atoi( COM_ParseExt( buf_p, qtrue ) );
	maxlife = atoi( COM_ParseExt( buf_p, qtrue ) );
	angle = atoi( COM_ParseExt( buf_p, qtrue ) );
	anglevar = atoi( COM_ParseExt( buf_p, qtrue ) );
	accelangle = atoi( COM_ParseExt( buf_p, qtrue ) );
	accelanglevar = atoi( COM_ParseExt( buf_p, qtrue ) );
	minspeed = atof( COM_ParseExt( buf_p, qtrue ) );
	maxspeed = atof( COM_ParseExt( buf_p, qtrue ) );
	minaccel = atof( COM_ParseExt( buf_p, qtrue ) );
	maxaccel = atof( COM_ParseExt( buf_p, qtrue ) );
	minwavydist = atof( COM_ParseExt( buf_p, qtrue ) );
	maxwavydist = atof( COM_ParseExt( buf_p, qtrue ) );
	wavy = atoi( COM_ParseExt( buf_p, qtrue ) ) != 0;
	particles = atoi( COM_ParseExt( buf_p, qtrue ) ) != 0;
	gravitywell = atoi( COM_ParseExt( buf_p, qtrue ) ) != 0;
	gravitywellstrength = atof( COM_ParseExt( buf_p, qtrue ) );
	balllightning = atoi( COM_ParseExt( buf_p, qtrue ) ) != 0;
	minballradius = atof( COM_ParseExt( buf_p, qtrue ) );
	maxballradius = atof( COM_ParseExt( buf_p, qtrue ) );
	lightningvar = atof( COM_ParseExt( buf_p, qtrue ) );
	lightningsubdivisions = atof( COM_ParseExt( buf_p, qtrue ) );
	swarm = atoi( COM_ParseExt( buf_p, qtrue ) ) != 0;
	swarmfreq = atoi( COM_ParseExt( buf_p, qtrue ) );
	swarmdelta = atoi( COM_ParseExt( buf_p, qtrue ) );
}

void GhostTexture::SetTexel( int x, int y, unsigned int color ) {
	texels[x + y * width] = color;
}

void GhostTexture::Burn( void ) {
	int           y, x;
	int           r, g, b;
	int           color;
	unsigned int *line;
	unsigned int *data;

	if ( fade ) {
		for ( y = 1; y < height - 1; y++ ) {
			line = texels + y * width;
			for ( x = 1; x < width - 1; x++ ) {
				r = RED( line[x] ) - fadeamount;
				g = GREEN( line[x] ) - fadeamount;
				b = BLUE( line[x] ) - fadeamount;
				if ( r < 0 ) {
					r = 0;
				}
				if ( g < 0 ) {
					g = 0;
				}
				if ( b < 0 ) {
					b = 0;
				}
				line[x] = (byte)r | ( (byte)g << 8 ) | ( (byte)b << 16 );
			}
		}
	} else if ( blur ) {
		for ( y = 1; y < height - 1; y++ ) {
			line = texels + y * width;
			for ( x = 1; x < width - 1; x++ ) {
				r = ( RED( line[x] ) + RED( line[x - 1] ) + RED( line[x + 1] ) + RED( line[width + x] ) ) >> 2;
				r -= bluramount;
				g = ( GREEN( line[x] ) + GREEN( line[x - 1] ) + GREEN( line[x + 1] ) + GREEN( line[width + x] ) ) >> 2;
				g -= bluramount;
				b = ( BLUE( line[x] ) + BLUE( line[x - 1] ) + BLUE( line[x + 1] ) + BLUE( line[width + x] ) ) >> 2;
				b -= bluramount;
				if ( r < 0 ) {
					r = 0;
				}
				if ( g < 0 ) {
					g = 0;
				}
				if ( b < 0 ) {
					b = 0;
				}
				color = ( r & 0xff ) | ( ( g & 0xff ) << 8 ) | ( ( b & 0xff ) << 16 );
				if ( color > 0 ) {
					line[x] = color;
				}
			}
		}
	}

	data = texels;
	for ( x = 0; x < width; x++ ) {
		data[x] = 0;
	}

	for ( y = 0; y < height; y++ ) {
		data[y * width] = 0;
		data[y * width + width - 1] = 0;
	}

	line = texels + width * ( height - 1 );
	for ( x = 0; x < width; x++ ) {
		line[x] = 0;
	}
}

unsigned int GhostTexture::ComputeOutCode( int x, int y, int xmin, int xmax, int ymin, int ymax ) {
	unsigned int code;

	code = 0;
	if ( y > ymax ) {
		code |= 1;
	} else if ( y < ymin ) {
		code |= 2;
	}

	if ( x > xmax ) {
		code |= 4;
	} else if ( x < xmin ) {
		code |= 8;
	}

	return code;
}

void GhostTexture::ClipAndDrawLine( Vector p0, Vector p1, int color ) {
	int          x0, y0, x1, y1;
	int          xmin, xmax, ymin, ymax;
	unsigned int outcode0, outcode1, outCodeOut;
	qboolean     accept, done;
	int          d, x, y, ax, ay, sx, sy, dx, dy;

	x0 = p0.x;
	y0 = p0.y;
	x1 = p1.x;
	y1 = p1.y;

	xmin = 0;
	xmax = width - 1;
	ymin = 0;
	ymax = height - 1;

	accept = qfalse;
	done = qfalse;
	outcode0 = ComputeOutCode( x0, y0, xmin, xmax, ymin, ymax );
	outcode1 = ComputeOutCode( x1, y1, xmin, xmax, ymin, ymax );

	do {
		if ( !( outcode0 | outcode1 ) ) {
			accept = qtrue;
			done = qtrue;
		} else if ( outcode0 & outcode1 ) {
			done = qtrue;
		} else {
			int x, y;

			outCodeOut = outcode0 ? outcode0 : outcode1;
			if ( outCodeOut & 1 ) {
				x = x0 + ( x1 - x0 ) * ( ymax - y0 ) / ( y1 - y0 );
				y = ymax;
			} else if ( outCodeOut & 2 ) {
				x = x0 + ( x1 - x0 ) * ( ymin - y0 ) / ( y1 - y0 );
				y = ymin;
			} else if ( outCodeOut & 4 ) {
				y = y0 + ( y1 - y0 ) * ( xmax - x0 ) / ( x1 - x0 );
				x = xmax;
			} else if ( outCodeOut * 8 ) {
				y = y0 + ( y1 - y0 ) * ( xmin - x0 ) / ( x1 - x0 );
				x = xmin;
			} else {
				x = x0;
				y = y0;
			}

			if ( outCodeOut == outcode0 ) {
				x0 = x;
				y0 = y;
				outcode0 = ComputeOutCode( x0, y0, xmin, xmax, ymin, ymax );
			} else {
				x1 = x;
				y1 = y;
				outcode1 = ComputeOutCode( x1, y1, xmin, xmax, ymin, ymax );
			}
		}
	} while ( !done );

	if ( !accept ) {
		return;
	}

	dx = x1 - x0;
	ax = abs( dx ) << 1;
	sx = ( dx < 0 ) ? -1 : 1;
	dy = y1 - y0;
	ay = abs( dy ) << 1;
	sy = ( dy < 0 ) ? -1 : 1;

	x = x0;
	y = y0;
	if ( ax > ay ) {
		d = ay - ( ax >> 1 );
		for ( ;; ) {
			SetTexel( x, y, color );
			if ( x == x1 ) {
				return;
			}
			if ( d >= 0 ) {
				y += sy;
				d -= ax;
			}
			x += sx;
			d += ay;
		}
	} else {
		d = ax - ( ay >> 1 );
		for ( ;; ) {
			SetTexel( x, y, color );
			if ( y == y1 ) {
				return;
			}
			if ( d >= 0 ) {
				x += sx;
				d -= ay;
			}
			y += sy;
			d += ax;
		}
	}
}

Vector GhostTexture::RotateVector( Vector v, float angle ) {
	Vector r;
	float  rad;

	rad = angle * ( M_PI / 180.0 );
	r.x = v.x * cos( rad ) - v.y * sin( rad );
	r.y = v.y * cos( rad ) + v.x * sin( rad );

	return r;
}

void GhostTexture::GenerateLightning( Vector p1, Vector p2, int color, float angleVar, int numSubdivisions, int maxSubdivisions ) {
	Vector mid;
	Vector delta;
	float  length;

	if ( numSubdivisions == maxSubdivisions ) {
		p1.x += 0.5;
		p1.y += 0.5;
		p2.x += 0.5;
		p2.y += 0.5;
		ClipAndDrawLine( p1, p2, color );
		return;
	}

	numSubdivisions++;
	delta = p2 - p1;
	length = delta.length() * 0.5;
	delta.normalize();
	delta = length * RotateVector( delta, RandomizeRange( -angleVar, angleVar ) );
	mid = p1 + delta;

	GenerateLightning( p1, mid, color, angleVar, numSubdivisions, maxSubdivisions );
	GenerateLightning( mid, p2, color, angleVar, numSubdivisions, maxSubdivisions );
}

void ParticleEmitter::Emit( float currentTime ) {
	float     rate;
	float     delta;
	Particle *p;

	rate = GetRate();
	delta = currentTime - lastemittime;
	if ( rate != 0 ) {
		while ( delta > rate ) {
			p = new Particle( position, GetVelocity(), GetAcceleration(), srccolor, dstcolor, GetColorRate(), wavy,
				GetWavyDistance(), currentTime, GetDieTime( currentTime ), maxspeed, position, IsSwarm(), swarmfreq, swarmdelta );
			particlelist.AddObject( p );
			delta -= rate;
			lastemittime = currentTime;
		}
	} else {
		lastemittime = currentTime;
	}
}

void GhostTexture::Update( void ) {
	int              i;
	int              j;
	int              numEmitters;
	float            currentTime;
	ParticleEmitter *pe;
	Particle        *p;

	currentTime = backEnd.refdef.time / 1000.0;
	numEmitters = emitters.NumObjects();
	for ( i = 1; i <= numEmitters; i++ ) {
		pe = emitters.ObjectAt( i );
		if ( pe->IsGravityWell() ) {
			break;
		}

		if ( pe->IsBallLightning() ) {
			Vector p1;
			Vector p2;

			if ( pe->GetBallLightningRadius() ) {
				p1 = pe->GetPosition();
				p2 = pe->GetVelocity();
				p2.normalize();
				p2 *= pe->GetBallLightningRadius();
				p2 += p1;
				GenerateLightning( p1, p2, pe->GetSrcColor(), pe->GetLightningVar(), 0, pe->GetLightningSubdivisions() );
			}
		} else if ( pe->IsParticles() ) {
			pe->Emit( currentTime );
		} else {
			Vector pos;

			pos = pe->GetPosition();
			SetTexel( pos.x, pos.y, pe->GetSrcColor() );
		}

		for ( j = pe->particlelist.NumObjects(); j >= 1; j-- ) {
			p = pe->particlelist.ObjectAt( j );
			p->Update( currentTime );
			if ( ( p->position.x >= width ) || ( p->position.x < 0 ) || ( p->position.y >= height ) || ( p->position.y < 0 ) ||
				( currentTime > p->GetDieTime() ) ) {
				delete p;
				pe->particlelist.RemoveObjectAt( j );
			} else {
				SetTexel( p->position.x, p->position.y, p->color );
			}
		}
	}
}

int lastTime;

void R_UpdateGhostTextures( void ) {
	int           i;
	int           num;
	GhostTexture *gt;

	frameTime = backEnd.refdef.time - lastTime;
	lastTime = backEnd.refdef.time;

	num = ghostManager.textures.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		gt = ghostManager.textures.ObjectAt( i );
		gt->Update();
		gt->Burn();
		GL_Bind( gt->image );
		qglTexImage2D( GL_TEXTURE_2D, 0, 3, gt->width, gt->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, gt->texels );
	}
}

void R_SetGhostImage( const char *name, image_t *image ) {
	int           i;
	int           num;
	GhostTexture *gt;

	num = ghostManager.textures.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		gt = ghostManager.textures.ObjectAt( i );
		if ( gt->name == name ) {
			gt->image = image;
		}
	}
}

GhostManager::GhostManager( void ) {
}

GhostManager::~GhostManager( void ) {
}

GhostTexture::GhostTexture( void ) {
	image = NULL;
	texels = NULL;
}

ParticleEmitter::ParticleEmitter( void ) {
	lastemittime = tr.refdef.time / 1000.0;
}

ParticleEmitter::ParticleEmitter( Vector position, float minSpeed, float maxSpeed, float angle, float angleVar, float minAccSpeed, float maxAccSpeed, float accAngle, float accAngleVar, float minRate, float maxRate, int srcColor, int dstColor, float minColorRate, float maxColorRate, int wavy, float minWavyDist, float maxWavyDist, float minLife, float maxLife, int particles, int gravityWell, float gravityWellStrength, int ballLightning, int minBallLightningRadius, int maxBallLightningRadius, float lightningVar, int lightningSubdivisions, int swarm, int swarmfreq, int swarmdelta ) {
	this->position = position;
	minspeed = minSpeed;
	maxspeed = maxSpeed;
	this->angle = angle;
	anglevar = angleVar;
	minaccel = minAccSpeed;
	maxaccel = maxAccSpeed;
	accelangle = accAngle;
	accelanglevar = accAngleVar;
	minrate = 1.0 / minRate;
	maxrate = 1.0 / maxRate;
	srccolor = srcColor;
	dstcolor = dstColor;
	mincolorrate = minColorRate;
	maxcolorrate = maxColorRate;
	this->wavy = wavy;
	minwavydist = minWavyDist;
	maxwavydist = maxWavyDist;
	minlife = minLife;
	maxlife = maxLife;
	this->particles = particles;
	gravitywell = gravityWell;
	gravitywellstrength = gravityWellStrength;
	balllightning = ballLightning;
	minballradius = minBallLightningRadius;
	maxballradius = maxBallLightningRadius;
	lightningvar = lightningVar;
	lightningsubdivisions = lightningSubdivisions;
	this->swarm = swarm;
	this->swarmfreq = swarmfreq;
	this->swarmdelta = swarmdelta;
	lastemittime = starttime = tr.refdef.time / 1000.0;
	baseacceleration = Vector( "0 0 0" );
}

ParticleEmitter::~ParticleEmitter( void ) {
	int       i;
	Particle *p;

	for ( i = particlelist.NumObjects(); i >= 1; i-- ) {
		p = particlelist.ObjectAt( i );
		particlelist.RemoveObjectAt( i );
		delete p;
	}
}

void LoadGHOST( const char *name, byte **pic, int *width, int *height ) {
	char            *buffer;
	char            *buf_p;
	int              numEmitters;
	int              size;
	int              i;
	GhostTexture    *gt;
	ParticleEmitter *pe;

	ri.FS_ReadFile( name, (void **)&buffer );
	if ( !buffer ) {
		return;
	}

	buf_p = buffer;
	COM_ParseExt( &buf_p, qtrue );
	*width = atoi( COM_ParseExt( &buf_p, qtrue ) );
	*height = atoi( COM_ParseExt( &buf_p, qtrue ) );
	numEmitters = atoi( COM_ParseExt( &buf_p, qtrue ) );
	size = *width * *height;
	*pic = (byte *)calloc( 1, size * 4 );

	gt = new GhostTexture;
	gt->width = *width;
	gt->height = *height;
	gt->name = name;
	gt->texels = (unsigned int *)calloc( 4, size );
	gt->blur = atoi( COM_ParseExt( &buf_p, qtrue ) ) != 0;
	gt->bluramount = atof( COM_ParseExt( &buf_p, qtrue ) );
	gt->fade = atoi( COM_ParseExt( &buf_p, qtrue ) ) != 0;
	gt->fadeamount = atoi( COM_ParseExt( &buf_p, qtrue ) );
	ghostManager.textures.AddObject( gt );

	for ( i = 0; i < numEmitters; i++ ) {
		pe = new ParticleEmitter;
		gt->emitters.AddObject( pe );
		pe->Load( &buf_p );
	}
}

GhostManager ghostManager;
