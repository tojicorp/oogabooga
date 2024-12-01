
// #include "globals.c"
#include "utils.c"
#include "transform_utils.c"
#include "range.c"
#include "collision.c"

#define SPRITE_PIXEL_SIZE 16
#define TARGET_RENDER_WIDTH 320

#define DOOR_POS_X 178
#define DOOR_POS_Y 258

typedef struct Sprites
{
	Gfx_Image *player;
	Gfx_Image *weapons;
	Gfx_Image *walls;
	Gfx_Image *particles;
	Gfx_Image *enemies;
	Gfx_Image *projectiles;
	Gfx_Image *cursor;
	Gfx_Image *health_bar;
	Gfx_Image *door;
	Gfx_Image *rewards;
} Sprites;

typedef struct SpriteParticle
{
	bool active;
	Vector2 position;
	Vector2 velocity;
	int sprite_cell_start_x;
	int sprite_cell_start_y;
	int animation_frame_count;
	int current_frame;
	float current_animation_timer;
	float time_per_frame;
	float rotation;

	// Projectiles
	bool player_projectile;
	float distance_limit;
	float current_distance;
	float damage;
} SpriteParticle;

typedef struct WorldFrame
{
	Vector2 world_mouse_pos;
} WorldFrame;

typedef enum
{
	IDLE,
	WALK,
	ATTACK,
	ROLLING
} EntAnimation;

typedef enum
{
	PLAYER,
	BAT,
	SKULL,
	MAX_ENT_TYPE
} EntType;

typedef struct Entity
{
	Vector2 position;
	bool active;
	float speed;
	int health;
	int max_health;
	bool flip_x;

	float knockback_timer;
	float attack_cooldown_timer;
	float dodge_roll_timer;
	float collision_radius;

	int current_animation_frame;
	int idle_animation_frame_start_x;
	int idle_animation_frame_start_y;

	EntAnimation animation;
	EntType type;

} Entity;

typedef struct Game
{
	SpriteParticle *projectiles;
	Entity *enemies;
	Entity player;
	Range2f *walls;
} Game;

Game game = {0};
WorldFrame world_frame = {0};
Sprites sprites = {0};

#define DEFAULT_DISTANCE_LIMIT 300.0f
SpriteParticle new_projectile(bool player_projectile)
{
	SpriteParticle p;
	p.active = true;
	p.distance_limit = DEFAULT_DISTANCE_LIMIT;
	p.player_projectile = player_projectile;
	return p;
}

// :camera
Matrix4 construct_view_matrix(Vector2 pos, float zoom)
{
	Matrix4 view = m4_identity();
	// translate into position
	view = m4_translate(view, v3(pos.x, pos.y, 0));
	// scale the zoom
	view = m4_scale(view, v3(1.0 / zoom, 1.0 / zoom, 1.0));
	return view;
}

Vector2 get_mouse_pos_in_current_space()
{
	float mouse_x = input_frame.mouse_x;
	float mouse_y = input_frame.mouse_y;

	// this is a bit icky, but we're using the draw frame's matricies if valid. If not, we default to world space
	Matrix4 proj = draw_frame.projection;
	// if (draw_frame) {
	// 	proj = draw_frame.projection;
	// } else {
	// 	proj = world_frame.world_proj;
	// }
	Matrix4 view;
	view = draw_frame.camera_xform;
	// if (draw_frame) {
	// view = draw_frame.camera_xform;
	// } else {
	// 	view = world_frame.world_view;
	// }

	float window_w = window.width;
	float window_h = window.height;

	// Normalize the mouse coordinates
	float ndc_x = (mouse_x / (window_w * 0.5f)) - 1.0f;
	float ndc_y = (mouse_y / (window_h * 0.5f)) - 1.0f;

	// Transform to world coordinates
	Vector4 world_pos = v4(ndc_x, ndc_y, 0, 1);
	world_pos = m4_transform(m4_inverse(proj), world_pos);
	world_pos = m4_transform(view, world_pos);
	// log("%f, %f", world_pos.x, world_pos.y);

	// Return as 2D vector
	return (Vector2){world_pos.x, world_pos.y};
}

boolean is_entity_invinsible(Entity entity)
{
	return false;
}

void draw_health_bar(Matrix4 xform, int max_health, int health)
{
}

void render_particle(SpriteParticle *particle, Gfx_Image *sprite)
{
	Matrix4 xform = m4_scalar(1.0);
	xform = m4_translate(xform, (Vector3){particle->position.x, particle->position.y, 0});
	xform = m4_translate(xform, (Vector3){-SPRITE_PIXEL_SIZE * 0.5f, -SPRITE_PIXEL_SIZE * 0.5f, 0});

	xform = m4_translate(xform, (Vector3){SPRITE_PIXEL_SIZE / 2, SPRITE_PIXEL_SIZE / 2, 0});
	xform = m4_rotate_z(xform, particle->rotation);
	xform = m4_translate(xform, (Vector3){-SPRITE_PIXEL_SIZE / 2, -SPRITE_PIXEL_SIZE / 2, 0});

	Draw_Quad *quad = draw_image_xform(
		sprite,
		xform,
		(Vector2){16, 16},
		COLOR_WHITE);
	quad->uv = get_uv_coords(
		get_image_size(sprite),
		(Vector2){particle->sprite_cell_start_x + (float)particle->current_frame, particle->sprite_cell_start_y},
		SPRITE_PIXEL_SIZE);
}

void render_entity(Entity *entity)
{
	if (!entity->active)
	{
		return;
	}

	Vector2 sprite_size = get_image_size(sprites.enemies);
	Matrix4 xform = m4_scalar(1.0);
	xform = m4_translate(xform, v3(entity->position.x, entity->position.y, 0.0));
	Matrix4 xform_before_flip = xform;
	if (entity->flip_x)
	{
		xform = flip_sprite_x(xform);
	}

	Draw_Quad *quad =
		draw_image_xform(sprites.enemies, xform,
						 v2(SPRITE_PIXEL_SIZE, SPRITE_PIXEL_SIZE), COLOR_WHITE);
	quad->userdata[0].x = 1;
	quad->userdata[0].y = 0;

	if (entity->knockback_timer > 0)
	{
		quad->userdata[0].y = 1;
	}

	// @TODO: Maybe we should just store this as a v2?
	if (entity->animation == IDLE)
	{
		quad->uv = get_uv_coords(
			sprite_size,
			v2(entity->current_animation_frame + entity->idle_animation_frame_start_x,
			   entity->idle_animation_frame_start_y),
			SPRITE_PIXEL_SIZE);
	}
	else
	{
		assert(false);
	}

	draw_health_bar(xform_before_flip, entity->max_health, entity->health);
}

void update_and_draw_projectiles(Gfx_Image *sprite, Game *game, float64 delta_t)
{
	for (int i = 0; i < growing_array_get_valid_count(game->projectiles); i++)
	{

		SpriteParticle *proj = &game->projectiles[i];

		if (!proj->active)
		{

			continue;
		}

		proj->current_animation_timer += (float)delta_t;

		if (proj->current_animation_timer >= proj->time_per_frame)
		{
			proj->current_animation_timer = 0.0f;
			if (proj->current_frame < proj->animation_frame_count - 1)
			{
				proj->current_frame++;
			}
		}

		Vector2 frame_positon_velocity = (Vector2){
			proj->velocity.x * (float)delta_t,
			proj->velocity.y * (float)delta_t};
		proj->current_distance += v2_length(frame_positon_velocity);

		if (proj->current_distance >= proj->distance_limit)
		{

			proj->active = false;
		}

		proj->position = v2_add(proj->position, frame_positon_velocity);

		Vector2 center_pos = v2_add(game->player.position, (Vector2){SPRITE_PIXEL_SIZE * 0.5f, SPRITE_PIXEL_SIZE * 0.5f});

		if (!proj->player_projectile)
		{
			if (!is_entity_invinsible(game->player) && circles_overlap(center_pos, game->player.collision_radius, proj->position, 4))
			{

				proj->active = false;
				// spawn_projectile_particle(game, proj, 0);
				// damage_player(&game->player, v2_normalize(proj->velocity), proj->damage);
			}
		}
		else
		{
			for (int j = 0; j < growing_array_get_valid_count(game->enemies); j++)
			{
				Entity *enemy = &game->enemies[j];
				if (!enemy->active)
				{
					continue;
				}
				Vector2 center_position = v2_add(enemy->position, (Vector2){SPRITE_PIXEL_SIZE * 0.5f, SPRITE_PIXEL_SIZE * 0.5f});
				if (circles_overlap(proj->position, 6, center_position, 6))
				{
					// knockback_entity(enemy, v2_normalize(proj->velocity));
					proj->active = false;

					enemy->health -= proj->damage;
					// spawn_projectile_particle(game, proj, 1);
					break;
				}
			}
		}

		if (proj->active)
		{
			// for (int j = 0; j < growing_array_get_valid_count(game->walls); j++) {
			//     if (rect_circle_collision(game->walls[j], proj->position, 4)) {
			//         proj->active = false;
			//         // spawn_projectile_particle(game, proj, 1);
			//     }
			// }

			// for (int j = 0; j < growing_array_get_valid_count(game->doors); j++) {
			//     Vector4 door_rect = (Vector4) {(int)game->doors[j].position.x, (int)game->doors[j].position.y, 12, 12};
			//     if (rect_circle_collision(door_rect, proj->position, 4)) {
			//         proj->active = false;
			//         // spawn_projectile_particle(game, proj, 1);
			//     }
			// }
			render_particle(proj, sprite);
		}
	}

	// Loop over the particles backwards so we can "safely" remove them
	for (int i = growing_array_get_valid_count(game->projectiles) - 1; i > -1;
		 i--)
	{
		SpriteParticle projectile = game->projectiles[i];
		if (!projectile.active)
		{
			growing_array_ordered_remove_by_index((void **)&game->projectiles, i);
		}
	}
}

bool rect_circle_collision(Range2f rect, Vector2 circle_center, float radius)
{
	Vector2 rect_min = rect.min;
	Vector2 size = rect.max;
	float dist_x = abs(circle_center.x - (rect_min.x + size.x / 2));
	float dist_y = abs(circle_center.y - (rect_min.y + size.y / 2));

	if (dist_x > (size.x / 2 + radius))
	{
		return false;
	}
	if (dist_y > (size.y / 2 + radius))
	{
		return false;
	}

	if (dist_x <= (size.x / 2))
	{
		return true;
	}
	if (dist_y <= (size.y / 2))
	{
		return true;
	}

	float dx = dist_x - size.x / 2;
	float dy = dist_y - size.y / 2;
	return (dx * dx + dy * dy <= (radius * radius));
}

int entry(int argc, char **argv)
{

	game.player = (Entity){.active = true, .speed = 100};
	sprites.player = load_image_from_disk(STR("./assets/player.png"), get_heap_allocator());
	sprites.cursor =
		load_image_from_disk(STR("./assets/cursor.png"), get_heap_allocator());

	sprites.particles =
		load_image_from_disk(STR("./assets/particles.png"), get_heap_allocator());
	sprites.enemies =
		load_image_from_disk(STR("./assets/enemies.png"), get_heap_allocator());
	sprites.projectiles = load_image_from_disk(STR("./assets/projectiles.png"), get_heap_allocator());

	growing_array_init((void **)&game.projectiles, sizeof(SpriteParticle),
					   get_heap_allocator());
	growing_array_init((void **)&game.enemies, sizeof(Entity),
					   get_heap_allocator());

	growing_array_add((void **)&game.enemies, &(Entity){.active = true});
	growing_array_init((void **)&game.walls, sizeof(Range2f),
					   get_heap_allocator());

	Vector4 left_wall = v4(-240, -270 / 2, 12, 270);
	Vector4 right_wall = v4(240 - 12, -270 / 2, 12, 270);
	Vector4 bottom_wall = v4(-240, -270 / 2, 480, 12);

	s32 y_pos = 270 / 2 - 12;
	Vector4 t_1 = v4(-240, y_pos, (s32)DOOR_POS_X, 12);

	growing_array_add((void **)&game.walls, &t_1);

	growing_array_add((void **)&game.walls, &left_wall);
	growing_array_add((void **)&game.walls, &right_wall);
	growing_array_add((void **)&game.walls, &bottom_wall);

	window.title = STR("Minimal Game");
	window.width = 1280;
	window.height = 800;
	float64 last_time = os_get_elapsed_seconds();

	float zoom = (float)window.width / (float)TARGET_RENDER_WIDTH;
	float scaled_render_height = (float)window.height / zoom;

	float half_width = TARGET_RENDER_WIDTH * 0.5f;
	float half_height = scaled_render_height * 0.5f;

	float fps_limit = 144;
	float min_frametime = 1.0 / fps_limit;

	bool paused = false;
	while (!window.should_close)
	{
		float64 now = os_get_elapsed_seconds();
		float64 delta_t = now - last_time;
		Vector2 player_input = v2(0, 0);

		if (delta_t < min_frametime)
		{
			os_high_precision_sleep((min_frametime - delta_t) * 1000.0);
			now = os_get_elapsed_seconds();
			delta_t = now - last_time;
		}

		if (is_key_just_released((s32)'P'))
		{
			paused = !paused;
		}

		if (paused)
		{
			delta_t = 0.0;
		}

		last_time = now;

		reset_temporary_storage();

		draw_frame.projection = m4_make_orthographic_projection(
			-half_width, half_width, -half_height, half_height, -1, 10);
		draw_frame.camera_xform = m4_make_scale(v3(1, 1, 1));

		world_frame.world_mouse_pos = screen_to_world();

		game.player.flip_x = world_frame.world_mouse_pos.x <
							 game.player.position.x + SPRITE_PIXEL_SIZE * 0.5f;

		if (is_key_down(KEY_ARROW_UP) || is_key_down((s32)'W'))
		{
			player_input.y += 1;
		}

		if (is_key_down(KEY_ARROW_DOWN) ||
			is_key_down((s32)'S'))
		{
			player_input.y -= 1;
		}

		if (is_key_down(KEY_ARROW_RIGHT) ||
			is_key_down((s32)'D'))
		{
			player_input.x += 1;
		}

		if (is_key_down(KEY_ARROW_LEFT) ||
			is_key_down((s32)'A'))
		{
			player_input.x -= 1;
		}

		float moveDistance = 15.0;
		float rotation_z = -calc_rotation_to_target(world_frame.world_mouse_pos, game.player.position);

		float delta_x = moveDistance * cos(rotation_z);
		float delta_y = moveDistance * sin(rotation_z);
		if (game.player.attack_cooldown_timer <= 0 &&
			game.player.dodge_roll_timer <= 0 &&
			is_key_just_pressed(MOUSE_BUTTON_LEFT))
		{
			Vector2 attack_direction = v2(cos(-rotation_z), sin(-rotation_z));
			SpriteParticle projectile = new_projectile(true);
			projectile.position =
				v2_add(game.player.position, v2(delta_x + SPRITE_PIXEL_SIZE * 0.5f,
												-delta_y + SPRITE_PIXEL_SIZE * 0.5f));
			// projectile.velocity = v2_mulf(attack_direction, weapon.velocity);
			projectile.velocity = v2_mulf(attack_direction, 100);
			projectile.sprite_cell_start_x = 0;
			projectile.sprite_cell_start_y = 1;
			projectile.current_frame = 0;
			projectile.time_per_frame = 0.015f;
			projectile.animation_frame_count = 2;
			projectile.rotation = rotation_z;
			// projectile.damage = weapon.damage_per_bullet;
			projectile.damage = 1;
			// projectile.distance_limit = weapon.distance_limit;
			projectile.distance_limit = 200;
			growing_array_add((void **)&game.projectiles, &projectile);
		}

		player_input = v2_normalize(player_input);

		Vector2 player_velocity =
			v2_mulf(player_input, game.player.speed * (float)delta_t);
		Vector2 center_pos =
          v2_add(game.player.position,
                 v2(SPRITE_PIXEL_SIZE * 0.5f, SPRITE_PIXEL_SIZE * 0.5f));
		Vector2 potential_center_pos_x =
			v2_add(center_pos, v2(player_velocity.x, 0));
		Vector2 potential_center_pos_y =
			v2_add(center_pos, v2(0, player_velocity.y));
		Vector2 potential_pos_x =
			v2_add(game.player.position, v2(player_velocity.x, 0));
		Vector2 potential_pos_y =
			v2_add(game.player.position, v2(0, player_velocity.y));
		bool can_move_x = true;
		bool can_move_y = true;

		for (int i = 0; i < growing_array_get_valid_count(game.walls); i++)
		{
			Range2f wall = game.walls[i];
			if (rect_circle_collision(wall, potential_center_pos_x,
									  game.player.collision_radius))
			{
				can_move_x = false;
			}

			if (rect_circle_collision(wall, potential_center_pos_y,
									  game.player.collision_radius))
			{
				can_move_y = false;
			}

			if (!can_move_x && !can_move_y)
			{
				break;
			}
		}

		if (game.player.active)
		{
			if (can_move_x)
			{
				game.player.position.x = potential_pos_x.x;
			}

			if (can_move_y)
			{
				game.player.position.y = potential_pos_y.y;
			}
		}

		update_and_draw_projectiles(sprites.projectiles, &game, delta_t);

		for (int i = 0; i < growing_array_get_valid_count(game.enemies);
			 i++)
		{
			Entity enemy = game.enemies[i];
			render_entity(&enemy);
		}

		Matrix4 walls_xform = m4_scalar(1.0);
		Vector2 walls_size = get_image_size(sprites.walls);
		walls_xform = m4_translate(
			walls_xform, v3(-walls_size.x * 0.5f, -walls_size.y * 0.5f, 0.0));
		push_z_layer(-1);
		draw_image_xform(sprites.walls, walls_xform, walls_size, COLOR_WHITE);

		Matrix4 player_xform = m4_scalar(1.0);

		player_xform =
			m4_translate(player_xform, v3(game.player.position.x, game.player.position.y, 0.0));

		Draw_Quad *quad =
			draw_image_xform(sprites.player, player_xform,
							 v2(SPRITE_PIXEL_SIZE, SPRITE_PIXEL_SIZE), COLOR_WHITE);
		Vector2 sprite_size = get_image_size(sprites.player);
		quad->uv = get_uv_coords(sprite_size, v2(0, 0), SPRITE_PIXEL_SIZE);

		Vector2 cursor_position =
			v2_add(world_frame.world_mouse_pos,
				   v2(-SPRITE_PIXEL_SIZE * 0.5f, -SPRITE_PIXEL_SIZE * 0.5f));
		draw_image(sprites.cursor, cursor_position,
				   v2(SPRITE_PIXEL_SIZE, SPRITE_PIXEL_SIZE), COLOR_WHITE);

		os_update();
		gfx_update();
	}

	return 0;
}