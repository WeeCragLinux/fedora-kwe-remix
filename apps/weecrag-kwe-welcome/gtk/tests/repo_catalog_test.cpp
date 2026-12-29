#include "core/repo_catalog.h"

#include <glib.h>

#include <set>
#include <string>

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  const auto& repos = weecrag::repository_catalog();
  g_assert_cmpint(static_cast<int>(repos.size()), ==, 3);
  std::set<std::string> ids;
  for (const auto& repo : repos) {
    g_assert_false(repo.id.empty());
    g_assert_false(repo.name.empty());
    g_assert_false(repo.package.empty());
    g_assert_true(ids.insert(repo.id).second);
    g_assert_true(weecrag::find_repository(repo.id) == &repo);
  }
  g_assert_null(weecrag::find_repository("unknown"));
  return g_test_run();
}
