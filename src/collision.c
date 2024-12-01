bool circles_overlap(Vector2 center1, float radius1, Vector2 center2, float radius2) {
    // Calculate the distance between the centers of the two circles
    float distance = v2_length(v2_sub(center1, center2));
    // Check if the distance is less than or equal to the sum of the radii
    if (distance <= (radius1 + radius2)) {
        return true;
    }

    return false;
}