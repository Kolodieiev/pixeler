node_keys = { "place", "addr:housenumber" }

local function preferred_name()
    local name = Find("name:uk")
    if name == "" then
        name = Find("name:en")
    end
    return name
end

function relation_scan_function()
    if Find("type") == "boundary" and Find("boundary") == "administrative" then
        local level = Find("admin_level")
        if level == "2" or level == "4" then
            Accept()
        end
    end
end

function node_function()
    local place = Find("place")
    local name = preferred_name()
    local rank, min_zoom
    if place == "city" then
        rank, min_zoom = 1, 4
    elseif place == "town" then
        rank, min_zoom = 2, 7
    elseif place == "village" then
        rank, min_zoom = 3, 10
    elseif place == "hamlet" or place == "suburb" or place == "quarter" then
        rank, min_zoom = 4, 12
    end
    if rank and name ~= "" then
        Layer("place", false)
        Attribute("class", place)
        Attribute("name", name)
        AttributeNumeric("rank", rank)
        MinZoom(min_zoom)
    end

    local number = Find("addr:housenumber")
    if number ~= "" then
        Layer("housenumber", false)
        Attribute("number", number)
        MinZoom(14)
    end
end

function way_function()
    local highway = Find("highway")
    if highway ~= "" and highway ~= "construction" and highway ~= "proposed" then
        local class, min_zoom, rank = "minor", 13, 0
        if highway == "motorway" or highway == "trunk" or highway == "motorway_link" or highway == "trunk_link" then
            class, min_zoom, rank = "motorway", 5, 5
        elseif highway == "primary" or highway == "primary_link" then
            class, min_zoom, rank = "primary", 7, 4
        elseif highway == "secondary" or highway == "secondary_link" then
            class, min_zoom, rank = "secondary", 9, 3
        elseif highway == "tertiary" or highway == "tertiary_link" then
            class, min_zoom, rank = "tertiary", 11, 2
        elseif highway == "residential" or highway == "unclassified" or highway == "living_street" then
            class, min_zoom, rank = "street", 12, 1
        end
        Layer("road", false)
        Attribute("class", class)
        AttributeNumeric("rank", rank)
        local name = preferred_name()
        if name ~= "" then
            Attribute("name", name, 13)
        end
        MinZoom(min_zoom)
    end

    if Find("railway") == "rail" then
        Layer("railway", false)
        MinZoom(9)
    end

    local closed = IsClosed()
    local natural = Find("natural")
    local waterway = Find("waterway")
    local landuse = Find("landuse")
    if closed and (natural == "water" or waterway == "riverbank" or landuse == "reservoir") then
        Layer("water", true)
        MinZoom(5)
    end
    if waterway == "river" or waterway == "canal" then
        Layer("waterway", false)
        Attribute("class", waterway)
        MinZoom(8)
    end
    if closed and (landuse == "forest" or natural == "wood" or Find("leisure") == "park") then
        Layer("landuse", true)
        Attribute("class", "forest")
        MinZoom(7)
    end
    local building = Find("building")
    if closed and building ~= "" and building ~= "no" then
        Layer("building", true)
        MinZoom(13)
        local number = Find("addr:housenumber")
        if number ~= "" then
            Attribute("number", number, 14)
        end
    end

    local level = 0
    if Find("boundary") == "administrative" then
        local own_level = Find("admin_level")
        if own_level == "2" or own_level == "4" then
            level = tonumber(own_level)
        end
    end
    while true do
        local relation = NextRelation()
        if not relation then
            break
        end
        local relation_level = tonumber(FindInRelation("admin_level"))
        if relation_level == 2 or relation_level == 4 then
            if level == 0 or relation_level < level then
                level = relation_level
            end
        end
    end
    if level ~= 0 and not IsMultiPolygon() then
        Layer("boundary", false)
        Attribute("level", tostring(level))
        MinZoom(4)
    end
end
