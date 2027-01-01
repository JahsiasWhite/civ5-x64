# Gives a test that writes the databases its own. Needs FROM and TO.
file(GLOB files "${FROM}/Civ5*Database.db" "${FROM}/Localization-*.db")
file(REMOVE_RECURSE "${TO}")
file(COPY ${files} DESTINATION "${TO}")
