

inline Matrix4 m4_scale_center(Matrix4 m, Vector3f32 scale, Vector2f32 size)
{
    m = m4_translate(m, v3(size.x * 0.5f, size.x * 0.5f, 0));
    m = m4_scale(m, scale);
    m = m4_translate(m, v3(-size.x * 0.5f, -size.x * 0.5f, 0));
    return m;
}

inline Matrix4 m4_rotate_center(Matrix4 m, float32 radians, Vector2f32 size)
{
    m = m4_translate(m, v3(size.x * 0.5f, size.x * 0.5f, 0));
    m = m4_rotate_z(m, radians);
    m = m4_translate(m, v3(-size.x * 0.5f, -size.x * 0.5f, 0));
    return m;
}