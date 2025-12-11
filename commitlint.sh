LAST_GIT_COMMIT_MSG="$(git log -1 --pretty=%B)"
echo "${LAST_GIT_COMMIT_MSG}" |  commitlint
