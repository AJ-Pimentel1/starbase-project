#include "graph.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

// this file is responsible for handling graph operations. Namely, validating that no two nodes share the same id, and that all links are valid. 
// we also implement Dijkstra's algorithm here. 
Node *find_node(Map *map, uint16_t id) {
    // Search through every node in the map.
    for (size_t i = 0; i < map->count; i++) {

        // Check whether this node has the requested ID.
        if (map->nodes[i].id == id) {
            return &map->nodes[i]; // returns the memory address of the struct rather than accessing the actual 
            // node struct
        }
    }

    // No node with this ID was found.
    return NULL;
}

bool validate_unique_ids(Map *map) {
    // we loop through each node in the map struct
    for (size_t i = 0; i < map->count; i++) {
        // fix node j
        for (size_t j = i + 1; j < map->count; j++) {
            // we then compare whether node i and node j have same id. 
            // we expect that each node has its own unique id. 
            // still a good sanity check. 
            if (map->nodes[i].id == map->nodes[j].id) {
                return false;
            }
        }
    }

    return true;
}

bool validate_links(Map *map) {
    // iterate through all nodes
    for (size_t i = 0; i < map->count; i++) {
        Node *node = &map->nodes[i];
        // now we want to iterate through all links in node i
        for (size_t j = 0; j < node->links.count; j++) {
            // save destination id
            uint16_t destination_id =
                node->links.links[j].destination_id;
            // verify that destination_id exists. 
            if (find_node(map, destination_id) == NULL) {
                return false;
            }
        }
    }

    return true;
}


/*
now we implement Dijkstra's. The algorithm follows these steps:
1) initialize every nodes distance to inf
2) set the starting nodes distance to 0.
3) find the unvisited node with the smallest known distance. 
4) visit that node and examine all its outgoing links
5) update neighboring distances if we;ve found a cheaper route.
6) repeat until no reachable unvisited nodes remain. 
*/ 


void initialize_paths(Map *map, PathInfo *paths, uint16_t start_id) {
    //iterate through all nodes in the map and initialize to inf and false. 
    for (size_t i = 0; i < map->count; i++) {
        paths[i].node_id = map->nodes[i].id; 
        paths[i].distance = INF;
        paths[i].previous_id = INF;
        paths[i].visited = false;
    }
    //we now set the starting nodes distance to 0. first we have to find it by looping over. 
    Node *start_node = find_node(map, start_id);

        if (start_node != NULL) {
            size_t index = start_node - map->nodes;
            paths[index].distance = 0;
        }
}
// step 3 of finding min distance. returns pointer to shortest node
PathInfo *find_min_distance(PathInfo *paths, size_t count) {
    // initialize shortst node to NULL
    PathInfo *min_node = NULL;
    // we now iterate through all paths
    for (size_t i = 0; i < count; i++) {
        // if they havent been explored, and Min node is null (first pass)
        // or the distance is less than the min node distance,
        // we store the address of the current PathInfo entry
        if (!paths[i].visited && paths[i].distance != INF) {
            if (min_node == NULL ||
                paths[i].distance < min_node->distance) {
                min_node = &paths[i];
            }
        }
    }

    return min_node;
}
// now we need to take the selected minimum node and inspect its neighbors
// we will update neighboring nodes if a cheaper route is discovered
void relax_edges(Map *map, PathInfo *paths, PathInfo *current) {
    // find the actual node struct in the map corresponding to our 
    //current PathInfo
    Node *current_node = find_node(map, current->node_id);
    // iterate over all links that the current node has
    for (size_t i = 0; i < current_node->links.count; i++) {
        // store a pointer to the current link we're examining
        Link *link = &current_node->links.links[i];
        // check whether adding this links weight would overflow
        // uint32_t. If it does we skip the link
        if (link->weight > INF - current->distance) {
            continue;
            // In C, unsigned arithmetic doesn't fail when it goes past 
            // the max value, so 4294952850 would just wrap around
            // to 4. Without the check, teh new distance would just come 
            //out as 4. moving distance to the otherside gives an equivalent 
            // test that can't overflow. current-> distance is never larger than INF
            // so INF-current->distance is always a valid value from 0 up to INF. 
        }
        // calculate the total distance to teh destination if we travel through current node. 
        uint32_t new_distance = current->distance + link->weight;
        // now we begin searching the paths array for the destination node
        for (size_t j = 0; j < map->count; j++) {
            // check whether this PathInfo entry represents our destination.
            if (paths[j].node_id == link->destination_id) {
                // only update destination if:
                // 1) it hasnt already been visited 
                // 2) we found a cheaper route than its current known distance. 
                if (!paths[j].visited &&
                    new_distance < paths[j].distance) {
                    //update cheapest known distance
                    paths[j].distance = new_distance;
                    // record the current node as the predecessor so we can reconstruct the shortest
                    //path later. 
                    paths[j].previous_id = current->node_id;
                }

                break;
            }
        }
    }
}

PathInfo *dijkstra(Map *map, uint16_t start_id) {

    // Make sure the starting node actually exists.
    if (find_node(map, start_id) == NULL) {
        return NULL;
    }

    // Allocate an array of PathInfo entries, one for each node.
    PathInfo *paths = malloc(map->count * sizeof(PathInfo));

    if (paths == NULL) {
        return NULL;
    }

    // Initialize all distances to INF, except the starting node (0).
    initialize_paths(map, paths, start_id);

    // Continue until every reachable node has been visited.
    while (true) {

        // Find the unvisited node with the smallest known distance.
        PathInfo *current = find_min_distance(paths, map->count);

        // If no reachable unvisited nodes remain, we're finished.
        if (current == NULL) {
            break;
        }

        // Examine outgoing links and update neighboring distances.
        relax_edges(map, paths, current);

        // Mark the current node as visited.
        current->visited = true;
    }

    // Return the completed shortest-path information.
    return paths;
}

// nowe we build our shortest route reconstruction logic
uint16_t *reconstruct_path(
    PathInfo *paths,
    size_t count,
    uint16_t start_id,
    uint16_t destination_id,
    size_t *path_length
) {
    *path_length = 0;

    // Find the destination in our paths array.
    PathInfo *destination = NULL;

    for (size_t i = 0; i < count; i++) {
        // find where the destination id is stored in paths. 
        if (paths[i].node_id == destination_id) {
            destination = &paths[i];
            break;
        }
    }

    // Destination doesn't exist or cannot be reached.
    if (destination == NULL || destination->distance == INF) {
        return NULL;
    }

    // Allocate enough space for the maximum possible path.
    uint16_t *path = malloc(count * sizeof(uint16_t));

    if (path == NULL) {
        return NULL;
    }

    // Start at the destination and work backward.
    uint32_t current_id = destination_id;

    while (current_id != INF) {

        // Find the current node in our paths array.
        PathInfo *current = NULL;

        for (size_t i = 0; i < count; i++) {
            if (paths[i].node_id == current_id) {
                current = &paths[i];
                break;
            }
        }

        if (current == NULL || *path_length >= count) {
            free(path);
            *path_length = 0;
            return NULL;
        }

        // Store this node in our path.
        path[(*path_length)++] = current->node_id;

        // Move backward to its predecessor.
        current_id = current->previous_id;
    }

    // Make sure we actually reached the requested starting node.
    if (path[*path_length - 1] != start_id) {
        free(path);
        *path_length = 0;
        return NULL;
    }

    // Reverse the array so it goes from start to destination.
    for (size_t i = 0; i < *path_length / 2; i++) {
        uint16_t temp = path[i];
        path[i] = path[*path_length - 1 - i];
        path[*path_length - 1 - i] = temp;
    }

    return path;
}

void list_locations(Map *map) {
    // for all locations
    for (size_t i = 0; i < map->count; i++) {
        //print node name
        printf("%s\n", map->nodes[i].name);
    }
}
// Searches for locations containing the search term.
// Returns an array of pointers to matching Nodes.
Node **search_locations(
    Map *map,
    const char *search_term,
    size_t *match_count
) {
    *match_count = 0;

    // Allocate enough space for the maximum possible matches.
    Node **matches = malloc(map->count * sizeof(Node *));

    if (matches == NULL && map->count > 0) {
        return NULL;
    }

    // Search every location.
    for (size_t i = 0; i < map->count; i++) {

        if (strstr(map->nodes[i].name, search_term) != NULL) {

            // Store a pointer to the matching node.
            matches[*match_count] = &map->nodes[i];

            // Increment the number of matches.
            (*match_count)++;
        }
    }

    return matches;
}

// slightly different implementation from find_node() which returns a pointer to a requested node from the id
// whereas this  function seeks to return a pointer to the requested node from the name of the node itself. 
Node *find_node_by_name(Map *map, const char *name) {
    for (size_t i = 0; i < map->count; i++) {
        // we use strcmp because this checks whether the entire strings are identical compared to 
        // strstr which just returns a partial match
        if (strcmp(map->nodes[i].name, name) == 0) {
            // return pointer to the requested node
            return &map->nodes[i];
        }
    }

    return NULL;
}

// now we can connect the pieces to our dijkstra implementation. 
void print_route(Map *map, const char *source, const char *destination) {
    // we first get pointers to the starting and destination nodes
    Node *start = find_node_by_name(map, source);
    Node *end = find_node_by_name(map, destination);
    // if either pointers are null we print an error. 
    if (start == NULL || end == NULL) {
        printf("Error: source or destination not found.\n");
        return;
    }
    // now we run dijkstra's to get a pointer to path info struct which contains all optimal paths. 
    PathInfo *paths = dijkstra(map, start->id);
    // if paths are null we return;
    if (paths == NULL) {
        printf("Error: could not calculate route.\n");
        return;
    }
    // init a path length 
    size_t path_length = 0;
    // reconstruct the path from our reconstruct_path function. 
    uint16_t *path = reconstruct_path(
        paths,
        map->count,
        start->id,
        end->id,
        &path_length
    );

    if (path == NULL) {
        printf("No route exists between %s and %s.\n", source, destination);
        free(paths);
        return;
    }

    printf("Route: ");

    for (size_t i = 0; i < path_length; i++) {
        Node *node = find_node(map, path[i]);
        printf("%s", node->name);

        if (i < path_length - 1) {
            printf(" -> ");
        }
    }

    printf("\nTotal distance: %u light years\n", paths[end - map->nodes].distance);

    free(path);
    free(paths);
}

bool add_link(Map *map, const char *start_name,
              const char *dest_name, uint16_t weight) {
    // using our rpeviously defined node by name func to obtain a pointer to the 
    // start and destination nodes. 
    Node *start = find_node_by_name(map, start_name);
    Node *dest = find_node_by_name(map, dest_name);
    // location validation. 
    if (start == NULL || dest == NULL) {
        return false;
    }
    // start links tells us how many outgoing links the starting node has
    // we iterate through all outgoing links and check if a link already points 
    // to our intended destination. 
    for (size_t i = 0; i < start->links.count; i++) {
        if (start->links.links[i].destination_id == dest->id) {
            // if it is, we update the weight only when the new weight is smaller
            if (weight < start->links.links[i].weight) {
                start->links.links[i].weight = weight;
            }
            // return immediately so we don't create a duplicate. 
            return true;
            }
        }
    // now suppose no new existing link was found. we need to make sure
    // that the adjacency list has enough capacity to hold another link

        // we start with initializing a new_capacity if the current
        // start count is already at its capacity
    if (start->links.count == start->links.capacity) {
        size_t new_capacity;
        
        // if capacity is 0 we set it equal to 4
        if (start->links.capacity == 0) {
            new_capacity = 4;
            // if it is anything else we simply double the capacity
            // as we did with the maps node array
        } else {
            new_capacity = start->links.capacity * 2;
        }
        // we assign realloc to new links so we dont lose our 
        // original pointer if allocation fails. 
        Link *new_links = realloc(
            start->links.links,
            new_capacity * sizeof(Link)
        );

        if (new_links == NULL) {
            return false;
        }
        // here is where we assign the new links to the start node. 
        start->links.links = new_links;
        // assign new capacity to start node. 
        start->links.capacity = new_capacity;
    }
    // now we write the new weight and dest id at the next available array position
    // hence why we increment count. 
    start->links.links[start->links.count].weight = weight;
    start->links.links[start->links.count].destination_id = dest->id;

    start->links.count++;

    return true;

}

// here is our delete link implementation

bool delete_link(Map *map, const char *start_name, const char *dest_name) {
    // get pointers to start and end nodes. 
    Node *start = find_node_by_name(map, start_name);
    Node *dest = find_node_by_name(map, dest_name);

    if (start == NULL || dest == NULL) {
        return false;
    }

    // Search for the link to the destination
    for (size_t i = 0; i < start->links.count; i++) {
        if (start->links.links[i].destination_id == dest->id) {

            // Shift all later links one position to the left
            for (size_t j = i; j < start->links.count - 1; j++) {
                start->links.links[j] = start->links.links[j + 1];
            }

            // Reduce the number of links
            start->links.count--;

            return true;
        }
    }

    // No matching link was found
    return false;
}

bool add_location(Map *map, const char *name) {
    // Make sure the name is valid
    if (name == NULL || strlen(name) == 0 || strlen(name) > 32) {
        return false;
    }

    // Make sure this location doesn't already exist
    if (find_node_by_name(map, name) != NULL) {
        return false;
    }

    // Find the next available ID
    uint16_t new_id = 1;

    for (size_t i = 0; i < map->count; i++) {
        if (map->nodes[i].id >= new_id) {
            if (map->nodes[i].id == UINT16_MAX) {
                return false;
            }
            new_id = map->nodes[i].id + 1;
        }
    }

    // Grow the node array if necessary
    if (map->count == map->capacity) {
        size_t new_capacity = (map->capacity == 0) ? 4 : map->capacity * 2;

        Node *new_nodes = realloc(map->nodes, new_capacity * sizeof(Node));

        if (new_nodes == NULL) {
            return false;
        }

        map->nodes = new_nodes;
        map->capacity = new_capacity;
    }

    // Create the new node
    Node new_node = {0};

    new_node.id = new_id;
    new_node.name_len = strlen(name);
    new_node.name = malloc(new_node.name_len + 1);

    if (new_node.name == NULL) {
        return false;
    }

    strcpy(new_node.name, name);

    // Add it to the map
    map->nodes[map->count] = new_node;
    map->count++;

    return true;
}

bool delete_location(Map *map, const char *name) {
    Node *target = find_node_by_name(map, name);

    // Make sure the location exists
    if (target == NULL) {
        return false;
    }
    // set target id var
    uint16_t target_id = target->id;

    // Remove all links pointing to this location
    for (size_t i = 0; i < map->count; i++) {
        Node *current = &map->nodes[i];

        for (size_t j = 0; j < current->links.count; ) {
            
            if (current->links.links[j].destination_id == target_id) {
                for (size_t k = j; k < current->links.count - 1; k++) {
                    current->links.links[k] = current->links.links[k + 1];
                }

                current->links.count--;
            } else {
                j++;
            }
        }
    }

    // Find the target node's index
    size_t target_index = target - map->nodes;

    // Free the target node's allocated memory
    free_node(target);

    // Shift remaining nodes left
    for (size_t i = target_index; i < map->count - 1; i++) {
        map->nodes[i] = map->nodes[i + 1];
    }

    // Update the number of nodes
    map->count--;

    return true;
}

