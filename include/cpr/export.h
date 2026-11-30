#ifndef CPR_EXPORT_H
#define CPR_EXPORT_H

/**
 * EXPORT_CPR controls the visibility of public API entities when cpr is built as
 * a C++20 module (see 'modules/cpr.cxx').
 *
 * - In a normal header-based build EXPORT_CPR expands to nothing, so the headers
 *   compile unchanged.
 * - In the module build 'cpr.cxx' defines EXPORT_CPR as 'export' before including
 *   the public headers, which turns every entity prefixed with EXPORT_CPR into
 *   part of the module's exported interface.
 *
 * Prefix every public type, function, or variable that should be visible to
 * module consumers with EXPORT_CPR.
 **/
#ifndef EXPORT_CPR
#define EXPORT_CPR
#endif

#endif
