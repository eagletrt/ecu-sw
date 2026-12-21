/*!
 * \file ecu-version.h
 *
 * \brief Version and build information of the ECU firmware.
 */

#ifndef ECU_VERSION_H
#define ECU_VERSION_H

/*! \brief Major version of the ECU firmware. */
#define ECU_VERSION_MAJOR (0U)
/*! \brief Minor version of the ECU firmware. */
#define ECU_VERSION_MINOR (1U)
/*! \brief Patch version of the ECU firmware. */
#define ECU_VERSION_PATCH (0U)

/*!
 * \brief Whether the firmware was built with uncommitted changes.
 *
 * \details GIT_DIRTY is set by scripts/version_info.py at build time.
 */
#define ECU_VERSION_DIRTY (GIT_DIRTY)

/*!
 * \brief Hash of the commit the firmware was built from.
 *
 * \details GIT_COMMIT is set by scripts/version_info.py at build time.
 */
#define ECU_VERSION_COMMIT_HASH (GIT_COMMIT)

/*!
 * \brief The timestamp of when the firmware was built.
 *
 * \details BUILD_TIME is set by scripts/version_info.py at build time.
 */
#define ECU_BUILD_TIME (BUILD_TIME)

#endif // ECU_VERSION_H
