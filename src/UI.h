#pragma once

namespace UI
{
	// Adds the "Long Rest Powers" page to SKSE Menu Framework, if it is installed.
	// Does nothing (and loads nothing) when the framework is absent.
	// Call at kDataLoaded, after Settings::Load().
	void Register();
}
